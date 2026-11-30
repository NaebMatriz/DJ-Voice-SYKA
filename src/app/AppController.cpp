#include "app/AppController.h"

#include "core/SampleNaming.h"
#include "i18n/Translator.h"

#include <QDateTime>
#include <QDir>
#include <QSettings>
#include <QStandardPaths>
#include <QThreadPool>
#include <QTimer>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>

namespace djv {

namespace {

constexpr double kMinBufferSeconds = 3.0;
constexpr double kMaxBufferSeconds = 60.0;

QString encodingKey(WavEncoding encoding)
{
    switch (encoding) {
    case WavEncoding::Pcm16:
        return QStringLiteral("pcm16");
    case WavEncoding::Pcm24:
        return QStringLiteral("pcm24");
    case WavEncoding::Float32:
        return QStringLiteral("float32");
    }
    return QStringLiteral("pcm16");
}

WavEncoding encodingFromKey(const QString& key)
{
    if (key == QLatin1String("pcm24"))
        return WavEncoding::Pcm24;
    if (key == QLatin1String("float32"))
        return WavEncoding::Float32;
    return WavEncoding::Pcm16;
}

} // namespace

AppController::AppController(QObject* parent)
    : QObject(parent)
    , library_(std::make_unique<SampleLibrary>())
    , soundboard_(std::make_unique<Soundboard>())
    , hotkeys_(std::make_unique<HotkeyManager>())
{
    levelTimer_ = new QTimer(this);
    levelTimer_->setInterval(50);
    connect(levelTimer_, &QTimer::timeout, this, &AppController::updateLevel);
    levelTimer_->start();

    connect(&exportWatcher_, &QFutureWatcher<ExportResult>::finished, this,
            &AppController::onExportFinished);
    connect(hotkeys_.get(), &HotkeyManager::pressed, this, &AppController::playSample);
    connect(hotkeys_.get(), &HotkeyManager::capturePressed, this, &AppController::captureNow);
    connect(library_.get(), &SampleLibrary::changed, this, &AppController::libraryChanged);
    connect(library_.get(), &SampleLibrary::changed, this, [this] {
        if (library_->isOpen())
            applyHotkeys();
    });
}

AppController::~AppController()
{
    if (exportWatcher_.isRunning())
        exportWatcher_.waitForFinished();
    stopCapture();
}

bool AppController::initialize(QString* error)
{
    dataDirectory_ = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dataDirectory_.isEmpty())
        dataDirectory_ = QDir::homePath() + QStringLiteral("/DJ Voice");
    if (!QDir().mkpath(dataDirectory_)) {
        if (error)
            *error = QStringLiteral("Cannot create the data folder %1").arg(dataDirectory_);
        return false;
    }

    QSettings settings;
    deviceId_ = settings.value(QStringLiteral("capture/device")).toString();
    const double seconds = settings.value(QStringLiteral("capture/bufferSeconds"), 5.0).toDouble();
    encoding_ = encodingFromKey(settings.value(QStringLiteral("capture/encoding"),
                                               QStringLiteral("pcm16")).toString());
    captureHotkey_ = settings.value(QStringLiteral("capture/hotkey"),
                                    QStringLiteral("Ctrl+Shift+F10")).toString();
    startOnLaunch_ = settings.value(QStringLiteral("capture/startOnLaunch"), true).toBool();

    ring_.setCapacitySeconds(seconds);

    const QString samplesDir = QDir(dataDirectory_).filePath(QStringLiteral("samples"));
    if (!library_->open(Database::defaultPath(), samplesDir, error))
        return false;

    QThreadPool::globalInstance()->setMaxThreadCount(2);
    applyHotkeys();

    if (startOnLaunch_) {
        QString captureError;
        if (!startCapture(&captureError))
            emit errorOccurred(captureError);
    }
    return true;
}

SampleLibrary* AppController::library() const
{
    return library_.get();
}

Soundboard* AppController::soundboard() const
{
    return soundboard_.get();
}

HotkeyManager* AppController::hotkeys() const
{
    return hotkeys_.get();
}

QVector<CaptureDeviceInfo> AppController::devices(QString* error) const
{
    return listCaptureDevices(error);
}

QVector<CaptureDeviceInfo> AppController::windows(QString* error) const
{
    return listCaptureWindows(error);
}

QString AppController::deviceId() const
{
    return deviceId_;
}

bool AppController::setDevice(const QString& id, QString* error)
{
    if (id == deviceId_)
        return true;
    const bool wasCapturing = isCapturing();
    stopCapture();
    deviceId_ = id;
    QSettings().setValue(QStringLiteral("capture/device"), deviceId_);
    if (wasCapturing)
        return startCapture(error);
    return true;
}

bool AppController::isCapturing() const
{
    return source_ != nullptr && source_->isRunning();
}

bool AppController::startCapture(QString* error)
{
    if (isCapturing())
        return true;

    QString createError;
    source_ = createCaptureSource(deviceId_, &createError);
    if (!source_) {
        source_.reset();
        if (error)
            *error = createError.isEmpty() ? QStringLiteral("No capture device is available.")
                                           : createError;
        return false;
    }

    CaptureSource* raw = source_.get();
    raw->setSink([this, raw](const float* frames, int64_t count) {
        if (frames == nullptr) {
            ring_.pushSilence(count);
            return;
        }
        const AudioFormat format = raw->format();
        if (format.isValid() && format != ring_.format())
            ring_.setFormat(format);
        ring_.push(frames, count);
    });

    QString startError;
    if (!raw->start(&startError)) {
        source_.reset();
        emit captureStateChanged(false);
        if (error)
            *error = startError;
        return false;
    }

    ring_.setFormat(raw->format());
    emit captureStateChanged(true);
    emit statusMessage(QStringLiteral("Capturing %1 at %2 Hz, %3 channel(s)")
                           .arg(raw->displayName())
                           .arg(raw->format().sampleRate)
                           .arg(raw->format().channels));
    return true;
}

void AppController::stopCapture()
{
    if (source_) {
        source_->stop();
        source_.reset();
    }
    emit captureStateChanged(false);
}

double AppController::bufferSeconds() const
{
    return ring_.capacitySeconds();
}

void AppController::setBufferSeconds(double seconds)
{
    const double clamped = std::clamp(seconds, kMinBufferSeconds, kMaxBufferSeconds);
    ring_.setCapacitySeconds(clamped);
    QSettings().setValue(QStringLiteral("capture/bufferSeconds"), clamped);
    emit statusMessage(T(QStringLiteral("Buffer length set to %1 s")).arg(clamped, 0, 'f', 0));
}

QString AppController::captureHotkey() const
{
    return captureHotkey_;
}

bool AppController::setCaptureHotkey(const QString& key, QString* error)
{
    const QString normalised = HotkeyManager::normaliseKeyName(key);
    if (!HotkeyManager::isValidKeyName(normalised)) {
        if (error)
            *error = QStringLiteral("\"%1\" is not a key combination DJ Voice understands.").arg(key);
        return false;
    }
    captureHotkey_ = normalised;
    QSettings().setValue(QStringLiteral("capture/hotkey"), captureHotkey_);
    applyHotkeys();
    return true;
}

WavEncoding AppController::encoding() const
{
    return encoding_;
}

void AppController::setEncoding(WavEncoding encoding)
{
    encoding_ = encoding;
    QSettings().setValue(QStringLiteral("capture/encoding"), encodingKey(encoding));
}

bool AppController::captureStartsOnLaunch() const
{
    return startOnLaunch_;
}

void AppController::setCaptureStartsOnLaunch(bool enabled)
{
    startOnLaunch_ = enabled;
    QSettings().setValue(QStringLiteral("capture/startOnLaunch"), enabled);
}

float AppController::level() const
{
    return ring_.recentPeak();
}

bool AppController::isSaving() const
{
    return saving_;
}

QString AppController::dataDirectory() const
{
    return dataDirectory_;
}

QString AppController::backendName() const
{
    return captureBackendName();
}

void AppController::captureNow()
{
    if (saving_) {
        emit statusMessage(QStringLiteral("Still saving the previous sample — one moment."));
        return;
    }
    if (!isCapturing()) {
        emit errorOccurred(QStringLiteral("Capture is off, so there is no audio to save."));
        return;
    }

    const AudioFormat format = ring_.format();
    const int64_t frames = static_cast<int64_t>(bufferSeconds() * format.sampleRate);
    PcmBuffer buffer;
    if (!ring_.readLast(frames, &buffer) || buffer.empty()) {
        emit errorOccurred(QStringLiteral("The buffer is still filling — try again in a second."));
        return;
    }

    const QDateTime now = QDateTime::currentDateTime();
    const QString baseName = formatSampleName(now);
    const QString path = uniqueFilePath(QDir(library_->samplesDirectory()), baseName);

    exportDisplayName_ = baseName;
    saving_ = true;
    emit statusMessage(T(QStringLiteral("Saving %1 s…")).arg(buffer.durationMs() / 1000.0, 0, 'f', 1));

    const WavEncoding encoding = encoding_;
    exportWatcher_.setFuture(QtConcurrent::run([buffer = std::move(buffer), path, encoding]() {
        ExportResult result;
        result.path = path;
        result.ok = writeWav(path, buffer, encoding, &result.message);
        return result;
    }));
}

void AppController::onExportFinished()
{
    const ExportResult result = exportWatcher_.result();
    saving_ = false;

    if (!result.ok) {
        emit errorOccurred(T(QStringLiteral("Saving failed: %1")).arg(result.message));
        return;
    }

    QString error;
    const auto record = library_->registerAudioFile(result.path, exportDisplayName_,
                                                    QStringLiteral("Captured"), &error);
    if (!record) {
        emit errorOccurred(error);
        return;
    }
    emit sampleSaved(*record);
    emit statusMessage(QStringLiteral("Saved \"%1\"").arg(record->name));
}

void AppController::playSample(qint64 sampleId)
{
    const SampleRecord record = library_->sample(sampleId);
    if (record.id < 0) {
        emit errorOccurred(QStringLiteral("That sample is no longer in the library."));
        return;
    }
    QString error;
    if (!soundboard_->playFile(record.id, record.path, &error))
        emit errorOccurred(error);
}

void AppController::applyHotkeys()
{
    QString error;
    const bool active = hotkeys_->apply(library_->bindings(), captureHotkey_, &error);
    if (active)
        emit hotkeyStateChanged(true, QStringLiteral("Hotkeys active: %1 to save, pads to play")
                                          .arg(captureHotkey_));
    else
        emit hotkeyStateChanged(false, error);
}

void AppController::updateLevel()
{
    emit levelChanged(ring_.recentPeak());
}

} // namespace djv
