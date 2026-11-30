#include "capture/WasapiCapture.h"

#include "capture/CaptureFactory.h"
#include "i18n/Translator.h"

#include <QSet>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <audioclient.h>
#include <audioclientactivationparams.h>
#include <ksmedia.h>
#include <mmdeviceapi.h>
#include <propvarutil.h>
#include <wrl.h>
#include <wrl/client.h>

#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace djv {

namespace {

// {a45c254e-df1c-4efd-8020-67d146a850e0}, 14
const PROPERTYKEY kDeviceFriendlyName = {
    {0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}},
    14};

QString fromWide(const wchar_t* text)
{
    return text != nullptr ? QString::fromWCharArray(text) : QString();
}

QString hresultText(HRESULT hr)
{
    wchar_t* buffer = nullptr;
    const DWORD length = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, static_cast<DWORD>(hr), 0, reinterpret_cast<wchar_t*>(&buffer), 0, nullptr);
    QString message;
    if (length > 0 && buffer != nullptr)
        message = QString::fromWCharArray(buffer, static_cast<int>(length)).trimmed();
    if (buffer != nullptr)
        LocalFree(buffer);
    if (message.isEmpty())
        message = QStringLiteral("HRESULT 0x%1").arg(static_cast<quint32>(hr), 8, 16, QLatin1Char('0'));
    return message;
}

QString friendlyName(IMMDevice* device)
{
    ComPtr<IPropertyStore> store;
    if (FAILED(device->OpenPropertyStore(STGM_READ, &store)))
        return {};
    PROPVARIANT value;
    PropVariantInit(&value);
    QString name;
    if (SUCCEEDED(store->GetValue(kDeviceFriendlyName, &value)) && value.vt == VT_LPWSTR)
        name = fromWide(value.pwszVal);
    PropVariantClear(&value);
    return name.isEmpty() ? QStringLiteral("Unnamed output device") : name;
}

struct ComScope {
    HRESULT result;
    explicit ComScope()
        : result(CoInitializeEx(nullptr, COINIT_MULTITHREADED))
    {
    }
    ~ComScope()
    {
        if (SUCCEEDED(result) || result == RPC_E_CHANGED_MODE)
            CoUninitialize();
    }
};

HRESULT openDevice(IMMDeviceEnumerator* enumerator, const QString& deviceId, IMMDevice** device)
{
    if (deviceId.isEmpty())
        return enumerator->GetDefaultAudioEndpoint(eRender, eConsole, device);
    const std::wstring id = deviceId.toStdWString();
    return enumerator->GetDevice(id.c_str(), device);
}

/// Converts an interleaved packet into float32.
///
/// `containerBits` is the size of one stored sample (wBitsPerSample), while
/// `validBits` is how many of those bits carry audio. A 24-bit stream packed
/// into 32-bit containers is common on Windows; reading it as three bytes per
/// sample produced noise instead of audio.
void convertPacket(const BYTE* data, UINT32 frames, int channels, bool isFloat, int validBits,
                   int containerBits, std::vector<float>& out)
{
    const size_t count = static_cast<size_t>(frames) * static_cast<size_t>(channels);
    const size_t bytesPerSample = static_cast<size_t>(containerBits) / 8;
    out.resize(count);

    if (isFloat && containerBits == 32) {
        std::memcpy(out.data(), data, count * sizeof(float));
        return;
    }
    for (size_t i = 0; i < count; ++i) {
        float value = 0.0f;
        const BYTE* sample = data + i * bytesPerSample;
        if (containerBits == 16) {
            qint16 raw = 0;
            std::memcpy(&raw, sample, 2);
            value = static_cast<float>(raw) / 32768.0f;
        } else if (containerBits == 24) {
            qint32 raw = static_cast<qint32>(sample[0] | (sample[1] << 8) | (sample[2] << 16));
            if (raw & 0x800000)
                raw |= ~0xFFFFFF;
            value = static_cast<float>(raw) / 8388608.0f;
        } else if (containerBits == 32) {
            qint32 raw = 0;
            std::memcpy(&raw, sample, 4);
            if (validBits > 0 && validBits < 32) {
                const int shift = 32 - validBits;
                raw >>= shift;
                value = static_cast<float>(raw) / static_cast<float>(1u << (validBits - 1));
            } else {
                value = static_cast<float>(raw) / 2147483648.0f;
            }
        }
        out[i] = value;
    }
}

} // namespace

struct WasapiLoopback::Shared {
    std::mutex mutex;
    std::condition_variable cv;
    bool started = false;
    QString error;
    AudioFormat format;
    std::vector<float> scratch;
};

WasapiLoopback::WasapiLoopback(QString deviceId)
    : deviceId_(std::move(deviceId))
    , shared_(std::make_shared<Shared>())
{
}

WasapiLoopback::~WasapiLoopback()
{
    stop();
}

QString WasapiLoopback::id() const
{
    return deviceId_;
}

QString WasapiLoopback::displayName() const
{
    std::lock_guard lock(shared_->mutex);
    return displayName_;
}

AudioFormat WasapiLoopback::format() const
{
    std::lock_guard lock(shared_->mutex);
    return shared_->format;
}

bool WasapiLoopback::isRunning() const
{
    return running_.load();
}

void WasapiLoopback::publishError(const QString& message)
{
    std::lock_guard lock(shared_->mutex);
    shared_->error = message;
    shared_->started = true;
    shared_->cv.notify_all();
}

bool WasapiLoopback::start(QString* error)
{
    if (running_.load())
        return true;
    if (thread_.joinable())
        stop();

    {
        std::lock_guard lock(shared_->mutex);
        shared_->started = false;
        shared_->error.clear();
    }
    stopRequested_.store(false);
    thread_ = std::thread(&WasapiLoopback::threadMain, this);

    std::unique_lock lock(shared_->mutex);
    const bool completed = shared_->cv.wait_for(lock, std::chrono::seconds(5),
                                                [this] { return shared_->started; });
    if (!completed || !shared_->error.isEmpty()) {
        const QString message = completed ? shared_->error
                                          : QStringLiteral("Timed out while opening the audio device.");
        lock.unlock();
        stopRequested_.store(true);
        if (thread_.joinable())
            thread_.join();
        if (error)
            *error = message;
        return false;
    }
    return true;
}

void WasapiLoopback::stop()
{
    stopRequested_.store(true);
    if (thread_.joinable())
        thread_.join();
    running_.store(false);
}

void WasapiLoopback::threadMain()
{
    ComScope com;
    if (FAILED(com.result) && com.result != RPC_E_CHANGED_MODE) {
        publishError(QStringLiteral("COM could not start: %1").arg(hresultText(com.result)));
        return;
    }

    auto fail = [this](const QString& stage, HRESULT hr) {
        publishError(QStringLiteral("%1: %2").arg(stage, hresultText(hr)));
    };

    ComPtr<IMMDeviceEnumerator> enumerator;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                  IID_PPV_ARGS(&enumerator));
    if (FAILED(hr)) {
        fail(QStringLiteral("Cannot reach the Windows audio service"), hr);
        return;
    }

    ComPtr<IMMDevice> device;
    hr = openDevice(enumerator.Get(), deviceId_, &device);
    if (FAILED(hr)) {
        fail(QStringLiteral("Audio output device is not available"), hr);
        return;
    }

    ComPtr<IAudioClient> client;
    hr = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                          reinterpret_cast<void**>(client.GetAddressOf()));
    if (FAILED(hr)) {
        fail(QStringLiteral("Cannot open the audio client"), hr);
        return;
    }

    WAVEFORMATEX* mixFormat = nullptr;
    hr = client->GetMixFormat(&mixFormat);
    if (FAILED(hr) || mixFormat == nullptr) {
        fail(QStringLiteral("Cannot read the device sample format"), hr);
        return;
    }

    const int channels = static_cast<int>(mixFormat->nChannels);
    const int sampleRate = static_cast<int>(mixFormat->nSamplesPerSec);
    const int containerBits = static_cast<int>(mixFormat->wBitsPerSample);
    int validBits = containerBits;
    bool isFloat = mixFormat->wFormatTag == WAVE_FORMAT_IEEE_FLOAT;
    if (mixFormat->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
        const auto* ext = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(mixFormat);
        isFloat = IsEqualGUID(ext->SubFormat, KSDATAFORMAT_SUBTYPE_IEEE_FLOAT);
        if (ext->Samples.wValidBitsPerSample > 0)
            validBits = ext->Samples.wValidBitsPerSample;
    }

    const REFERENCE_TIME bufferDuration = 10'000'000; // 1 s shared-mode buffer
    const DWORD eventFlags = AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK;
    bool useEvent = true;
    hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, eventFlags, bufferDuration, 0, mixFormat,
                            nullptr);
    if (FAILED(hr)) {
        useEvent = false;
        hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK,
                                bufferDuration, 0, mixFormat, nullptr);
    }
    CoTaskMemFree(mixFormat);
    if (FAILED(hr)) {
        fail(QStringLiteral("Cannot initialise loopback capture"), hr);
        return;
    }

    HANDLE event = nullptr;
    if (useEvent) {
        event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (event == nullptr || FAILED(client->SetEventHandle(event))) {
            useEvent = false;
        }
    }

    ComPtr<IAudioCaptureClient> capture;
    hr = client->GetService(IID_PPV_ARGS(&capture));
    if (FAILED(hr)) {
        if (event != nullptr)
            CloseHandle(event);
        fail(QStringLiteral("Cannot attach the capture client"), hr);
        return;
    }

    {
        std::lock_guard lock(shared_->mutex);
        shared_->format = AudioFormat{sampleRate, channels};
        displayName_ = friendlyName(device.Get());
        displayName_ = displayName_.isEmpty() ? QStringLiteral("System audio") : displayName_;
        shared_->started = true;
    }
    shared_->cv.notify_all();

    hr = client->Start();
    if (FAILED(hr)) {
        if (event != nullptr)
            CloseHandle(event);
        publishError(QStringLiteral("Cannot start loopback capture: %1").arg(hresultText(hr)));
        return;
    }

    running_.store(true);
    std::vector<float> scratch;
    while (!stopRequested_.load()) {
        if (useEvent)
            WaitForSingleObject(event, 200);
        else
            std::this_thread::sleep_for(std::chrono::milliseconds(5));

        UINT32 packetFrames = 0;
        while (SUCCEEDED(capture->GetNextPacketSize(&packetFrames)) && packetFrames > 0) {
            BYTE* data = nullptr;
            UINT32 frames = 0;
            DWORD flags = 0;
            if (FAILED(capture->GetBuffer(&data, &frames, &flags, nullptr, nullptr)))
                break;
            if (frames > 0) {
                if ((flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0 || data == nullptr) {
                    deliverSilence(static_cast<int64_t>(frames));
                } else {
                    convertPacket(data, frames, channels, isFloat, validBits, containerBits,
                                  scratch);
                    deliver(scratch.data(), static_cast<int64_t>(frames));
                }
            }
            capture->ReleaseBuffer(frames);
        }
    }

    client->Stop();
    if (event != nullptr)
        CloseHandle(event);
    running_.store(false);
}

struct WasapiProcessLoopback::Shared {
    std::mutex mutex;
    std::condition_variable cv;
    bool started = false;
    QString error;
    AudioFormat format;
    std::vector<float> scratch;
};

namespace {

/// Receives the result of ActivateAudioInterfaceAsync on the capture thread.
class ActivationHandler final
    : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
                                          IActivateAudioInterfaceCompletionHandler>
{
public:
    explicit ActivationHandler(HANDLE ready)
        : ready_(ready)
    {
    }

    STDMETHOD(ActivateCompleted)(IActivateAudioInterfaceAsyncOperation* operation) override
    {
        operation_ = operation;
        SetEvent(ready_);
        return S_OK;
    }

    ComPtr<IActivateAudioInterfaceAsyncOperation> operation_;

private:
    HANDLE ready_ = nullptr;
};

} // namespace

WasapiProcessLoopback::WasapiProcessLoopback(qint64 processId, QString displayName)
    : processId_(processId)
    , displayName_(std::move(displayName))
    , sourceId_(windowSourceId(processId))
    , shared_(std::make_shared<Shared>())
{
}

WasapiProcessLoopback::~WasapiProcessLoopback()
{
    stop();
}

QString WasapiProcessLoopback::id() const
{
    return sourceId_;
}

QString WasapiProcessLoopback::displayName() const
{
    std::lock_guard lock(shared_->mutex);
    return displayName_;
}

AudioFormat WasapiProcessLoopback::format() const
{
    std::lock_guard lock(shared_->mutex);
    return shared_->format;
}

bool WasapiProcessLoopback::isRunning() const
{
    return running_.load();
}

void WasapiProcessLoopback::publishError(const QString& message)
{
    {
        std::lock_guard lock(shared_->mutex);
        shared_->error = message;
    }
    shared_->cv.notify_all();
}

bool WasapiProcessLoopback::start(QString* error)
{
    if (running_.load())
        return true;
    if (thread_.joinable())
        stop();

    {
        std::lock_guard lock(shared_->mutex);
        shared_->started = false;
        shared_->error.clear();
        shared_->format = AudioFormat{};
    }

    running_.store(true);
    stopRequested_.store(false);
    thread_ = std::thread(&WasapiProcessLoopback::threadMain, this);

    std::unique_lock lock(shared_->mutex);
    const bool completed = shared_->cv.wait_for(lock, std::chrono::seconds(5),
                                                [this] { return shared_->started; });
    if (!completed || !shared_->error.isEmpty()) {
        const QString message =
            completed ? shared_->error
                      : QStringLiteral("Timed out while opening the window audio stream.");
        lock.unlock();
        stopRequested_.store(true);
        if (thread_.joinable())
            thread_.join();
        if (error)
            *error = message;
        return false;
    }
    return true;
}

void WasapiProcessLoopback::stop()
{
    stopRequested_.store(true);
    if (thread_.joinable())
        thread_.join();
    running_.store(false);
}

void WasapiProcessLoopback::threadMain()
{
    ComScope com;
    if (FAILED(com.result) && com.result != RPC_E_CHANGED_MODE) {
        publishError(QStringLiteral("COM could not start: %1").arg(hresultText(com.result)));
        return;
    }

    auto fail = [this](const QString& stage, HRESULT hr) {
        publishError(QStringLiteral("%1: %2").arg(stage, hresultText(hr)));
    };

    HANDLE ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (ready == nullptr) {
        publishError(QStringLiteral("Cannot prepare window audio capture"));
        return;
    }

    AUDIOCLIENT_ACTIVATION_PARAMS activation = {};
    activation.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
    activation.ProcessLoopbackParams.TargetProcessId = static_cast<DWORD>(processId_);
    activation.ProcessLoopbackParams.ProcessLoopbackMode =
        PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE;

    PROPVARIANT parameters;
    PropVariantInit(&parameters);
    parameters.vt = VT_BLOB;
    parameters.blob.cbSize = sizeof(activation);
    parameters.blob.pBlobData = reinterpret_cast<BYTE*>(&activation);

    ComPtr<ActivationHandler> handler = Microsoft::WRL::Make<ActivationHandler>(ready);
    ComPtr<IActivateAudioInterfaceAsyncOperation> operation;
    HRESULT hr = ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK,
                                             __uuidof(IAudioClient), &parameters, handler.Get(),
                                             operation.GetAddressOf());
    if (FAILED(hr)) {
        CloseHandle(ready);
        publishError(QStringLiteral("Window audio capture needs Windows 10 2004 or newer: %1")
                         .arg(hresultText(hr)));
        return;
    }

    if (WaitForSingleObject(ready, 5000) != WAIT_OBJECT_0) {
        CloseHandle(ready);
        publishError(QStringLiteral("Timed out while opening the window audio stream."));
        return;
    }

    HRESULT activateResult = E_FAIL;
    ComPtr<IUnknown> unknown;
    hr = operation->GetActivateResult(&activateResult, unknown.GetAddressOf());
    CloseHandle(ready);
    if (FAILED(hr)) {
        fail(QStringLiteral("Cannot open window audio capture"), hr);
        return;
    }
    if (FAILED(activateResult)) {
        publishError(QStringLiteral("The selected window cannot be captured, it may have closed: %1")
                         .arg(hresultText(activateResult)));
        return;
    }

    ComPtr<IAudioClient> client;
    hr = unknown.As(&client);
    if (FAILED(hr)) {
        fail(QStringLiteral("Cannot open the audio client"), hr);
        return;
    }

    WAVEFORMATEX waveFormat = {};
    waveFormat.nChannels = 2;
    waveFormat.nSamplesPerSec = 48000;
    waveFormat.wBitsPerSample = 32;
    waveFormat.nBlockAlign = static_cast<WORD>(waveFormat.nChannels * waveFormat.wBitsPerSample / 8);
    waveFormat.nAvgBytesPerSec = waveFormat.nSamplesPerSec * waveFormat.nBlockAlign;

    const REFERENCE_TIME bufferDuration = 2'000'000; // 200 ms
    const DWORD baseFlags = AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK;

    waveFormat.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
    hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED,
                            baseFlags | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM |
                                AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
                            bufferDuration, 0, &waveFormat, nullptr);
    if (FAILED(hr)) {
        hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, baseFlags, bufferDuration, 0, &waveFormat,
                                nullptr);
    }
    bool useEvent = true;
    if (FAILED(hr)) {
        useEvent = false;
        waveFormat.wFormatTag = WAVE_FORMAT_PCM;
        waveFormat.nSamplesPerSec = 44100;
        waveFormat.wBitsPerSample = 16;
        waveFormat.nBlockAlign = static_cast<WORD>(waveFormat.nChannels * waveFormat.wBitsPerSample / 8);
        waveFormat.nAvgBytesPerSec = waveFormat.nSamplesPerSec * waveFormat.nBlockAlign;
        hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, baseFlags, bufferDuration, 0, &waveFormat,
                                nullptr);
    }
    if (FAILED(hr)) {
        fail(QStringLiteral("Cannot initialise window audio capture"), hr);
        return;
    }

    HANDLE event = nullptr;
    if (useEvent) {
        event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (event == nullptr || FAILED(client->SetEventHandle(event))) {
            if (event != nullptr)
                CloseHandle(event);
            event = nullptr;
            useEvent = false;
        }
    }

    ComPtr<IAudioCaptureClient> capture;
    hr = client->GetService(IID_PPV_ARGS(capture.GetAddressOf()));
    if (FAILED(hr)) {
        if (event != nullptr)
            CloseHandle(event);
        fail(QStringLiteral("Cannot attach the capture client"), hr);
        return;
    }

    const bool isFloat = waveFormat.wFormatTag == WAVE_FORMAT_IEEE_FLOAT;
    const int validBits = static_cast<int>(waveFormat.wBitsPerSample);
    const int containerBits = static_cast<int>(waveFormat.wBitsPerSample);

    {
        std::lock_guard lock(shared_->mutex);
        shared_->format = AudioFormat{static_cast<int>(waveFormat.nSamplesPerSec),
                                      static_cast<int>(waveFormat.nChannels)};
        shared_->started = true;
    }
    shared_->cv.notify_all();

    hr = client->Start();
    if (FAILED(hr)) {
        if (event != nullptr)
            CloseHandle(event);
        publishError(QStringLiteral("Cannot start window audio capture: %1").arg(hresultText(hr)));
        return;
    }

    std::vector<float>& scratch = shared_->scratch;
    while (!stopRequested_.load()) {
        if (useEvent) {
            if (WaitForSingleObject(event, 200) != WAIT_OBJECT_0)
                continue;
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }

        UINT32 pending = 0;
        while (SUCCEEDED(capture->GetNextPacketSize(&pending)) && pending > 0) {
            BYTE* data = nullptr;
            UINT32 frames = 0;
            DWORD flags = 0;
            if (FAILED(capture->GetBuffer(&data, &frames, &flags, nullptr, nullptr)))
                break;
            if (frames > 0) {
                if ((flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0 || data == nullptr) {
                    deliverSilence(static_cast<int64_t>(frames));
                } else {
                    convertPacket(data, frames, static_cast<int>(waveFormat.nChannels), isFloat,
                                  validBits, containerBits, scratch);
                    deliver(scratch.data(), static_cast<int64_t>(frames));
                }
            }
            capture->ReleaseBuffer(frames);
        }
    }

    client->Stop();
    if (event != nullptr)
        CloseHandle(event);
    running_.store(false);
}

QVector<CaptureDeviceInfo> listCaptureWindows(QString* error)
{
    Q_UNUSED(error);
    struct Scan {
        QVector<CaptureDeviceInfo> windows;
        QSet<DWORD> seen;
        DWORD self = 0;
    } scan;
    scan.self = GetCurrentProcessId();

    EnumWindows(
        [](HWND window, LPARAM parameter) -> BOOL {
            auto* state = reinterpret_cast<Scan*>(parameter);
            if (IsWindowVisible(window) == FALSE)
                return TRUE;
            if (GetAncestor(window, GA_ROOT) != window)
                return TRUE;
            if ((GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) != 0)
                return TRUE;

            const int length = GetWindowTextLengthW(window);
            if (length <= 0)
                return TRUE;

            DWORD processId = 0;
            GetWindowThreadProcessId(window, &processId);
            if (processId == 0 || processId == state->self || state->seen.contains(processId))
                return TRUE;

            QString title(length + 1, QChar());
            const int copied = GetWindowTextW(window, reinterpret_cast<wchar_t*>(title.data()),
                                              length + 1);
            if (copied <= 0)
                return TRUE;
            title.truncate(copied);

            CaptureDeviceInfo info;
            info.id = windowSourceId(processId);
            info.name = title;
            info.description = QStringLiteral("Only the sound of this window");
            state->windows.append(info);
            state->seen.insert(processId);
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&scan));

    return scan.windows;
}

QVector<CaptureDeviceInfo> listCaptureDevices(QString* error)
{
    QVector<CaptureDeviceInfo> devices;
    ComScope com;
    if (FAILED(com.result) && com.result != RPC_E_CHANGED_MODE) {
        if (error)
            *error = QStringLiteral("COM could not start: %1").arg(hresultText(com.result));
        return devices;
    }

    ComPtr<IMMDeviceEnumerator> enumerator;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                  IID_PPV_ARGS(&enumerator));
    if (FAILED(hr)) {
        if (error)
            *error = QStringLiteral("Cannot reach the Windows audio service: %1")
                         .arg(hresultText(hr));
        return devices;
    }

    ComPtr<IMMDeviceCollection> collection;
    hr = enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &collection);
    if (FAILED(hr)) {
        if (error)
            *error = QStringLiteral("Cannot list output devices: %1").arg(hresultText(hr));
        return devices;
    }

    UINT count = 0;
    collection->GetCount(&count);
    for (UINT i = 0; i < count; ++i) {
        ComPtr<IMMDevice> device;
        if (FAILED(collection->Item(i, &device)))
            continue;
        LPWSTR id = nullptr;
        if (FAILED(device->GetId(&id)))
            continue;
        CaptureDeviceInfo info;
        info.id = fromWide(id);
        CoTaskMemFree(id);
        info.name = friendlyName(device.Get());
        info.description = QStringLiteral("%1 — system output (loopback)").arg(info.name);
        devices.append(info);
    }
    return devices;
}

std::unique_ptr<CaptureSource> createCaptureSource(const QString& deviceId, QString* error)
{
    if (isWindowSourceId(deviceId)) {
        const qint64 processId = processIdFromSourceId(deviceId);
        if (processId <= 0) {
            if (error)
                *error = QStringLiteral("The selected window is no longer available.");
            return nullptr;
        }
        QString title;
        for (const CaptureDeviceInfo& window : listCaptureWindows())
            if (window.id == deviceId) {
                title = window.name;
                break;
            }
        if (title.isEmpty())
            title = QStringLiteral("Application audio");
        return std::make_unique<WasapiProcessLoopback>(processId, title);
    }
    Q_UNUSED(error);
    return std::make_unique<WasapiLoopback>(deviceId);
}

bool captureBackendIsNative()
{
    return true;
}

QString captureBackendName()
{
    return T(QStringLiteral("Windows WASAPI loopback"));
}

} // namespace djv
