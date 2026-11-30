#include "capture/WasapiCapture.h"

#include "capture/CaptureFactory.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <audioclient.h>
#include <ksmedia.h>
#include <mmdeviceapi.h>
#include <propvarutil.h>
#include <wrl/client.h>

#include <chrono>
#include <cmath>
#include <condition_variable>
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

void convertPacket(const BYTE* data, UINT32 frames, int channels, bool isFloat, int bits,
                   std::vector<float>& out)
{
    const size_t count = static_cast<size_t>(frames) * static_cast<size_t>(channels);
    out.resize(count);

    if (isFloat && bits == 32) {
        std::memcpy(out.data(), data, count * sizeof(float));
        return;
    }
    for (size_t i = 0; i < count; ++i) {
        float value = 0.0f;
        if (bits == 16) {
            qint16 raw = 0;
            std::memcpy(&raw, data + i * 2, 2);
            value = static_cast<float>(raw) / 32768.0f;
        } else if (bits == 24) {
            const BYTE* p = data + i * 3;
            qint32 raw = static_cast<qint32>(p[0] | (p[1] << 8) | (p[2] << 16));
            if (raw & 0x800000)
                raw |= ~0xFFFFFF;
            value = static_cast<float>(raw) / 8388608.0f;
        } else if (bits == 32) {
            qint32 raw = 0;
            std::memcpy(&raw, data + i * 4, 4);
            value = static_cast<float>(raw) / 2147483648.0f;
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
    int bits = static_cast<int>(mixFormat->wBitsPerSample);
    bool isFloat = mixFormat->wFormatTag == WAVE_FORMAT_IEEE_FLOAT;
    if (mixFormat->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
        const auto* ext = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(mixFormat);
        isFloat = IsEqualGUID(ext->SubFormat, KSDATAFORMAT_SUBTYPE_IEEE_FLOAT);
        if (ext->Samples.wValidBitsPerSample > 0)
            bits = ext->Samples.wValidBitsPerSample;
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
                    convertPacket(data, frames, channels, isFloat, bits, scratch);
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
    Q_UNUSED(error);
    return std::make_unique<WasapiLoopback>(deviceId);
}

bool captureBackendIsNative()
{
    return true;
}

QString captureBackendName()
{
    return QStringLiteral("Windows WASAPI loopback");
}

} // namespace djv
