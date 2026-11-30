#pragma once

#include "capture/CaptureFactory.h"
#include "core/RingBuffer.h"
#include "core/WavFile.h"
#include "library/SampleLibrary.h"
#include "soundboard/HotkeyManager.h"
#include "soundboard/Soundboard.h"

#include <QFutureWatcher>
#include <QObject>

#include <memory>

class QTimer;

namespace djv {

struct ExportResult {
    bool ok = false;
    QString path;
    QString message;
};

/// Glue between capture, storage, hotkeys, playback and the UI.
///
/// The ring buffer receives frames from the capture thread; everything else
/// runs on the GUI thread.
class AppController : public QObject
{
    Q_OBJECT

public:
    explicit AppController(QObject* parent = nullptr);
    ~AppController() override;

    bool initialize(QString* error = nullptr);

    SampleLibrary* library() const;
    Soundboard* soundboard() const;
    HotkeyManager* hotkeys() const;

    QVector<CaptureDeviceInfo> devices(QString* error = nullptr) const;
    QVector<CaptureDeviceInfo> windows(QString* error = nullptr) const;
    QString deviceId() const;
    bool setDevice(const QString& id, QString* error = nullptr);

    bool isCapturing() const;
    bool startCapture(QString* error = nullptr);
    void stopCapture();

    double bufferSeconds() const;
    void setBufferSeconds(double seconds);

    QString captureHotkey() const;
    bool setCaptureHotkey(const QString& key, QString* error = nullptr);

    WavEncoding encoding() const;
    void setEncoding(WavEncoding encoding);

    bool captureStartsOnLaunch() const;
    void setCaptureStartsOnLaunch(bool enabled);

    float level() const;
    bool isSaving() const;
    QString dataDirectory() const;
    QString backendName() const;

public slots:
    void captureNow();
    void playSample(qint64 sampleId);

signals:
    void captureStateChanged(bool capturing);
    void levelChanged(float level);
    void sampleSaved(const SampleRecord& record);
    void statusMessage(const QString& message);
    void errorOccurred(const QString& message);
    void hotkeyStateChanged(bool active, const QString& message);
    void libraryChanged();

private:
    void applyHotkeys();
    void onExportFinished();
    void updateLevel();

    RingBuffer ring_{AudioFormat{48000, 2}, 5.0};
    std::unique_ptr<CaptureSource> source_;
    std::unique_ptr<SampleLibrary> library_;
    std::unique_ptr<Soundboard> soundboard_;
    std::unique_ptr<HotkeyManager> hotkeys_;
    QTimer* levelTimer_ = nullptr;
    QFutureWatcher<ExportResult> exportWatcher_;

    QString dataDirectory_;
    QString deviceId_;
    QString captureHotkey_ = QStringLiteral("Ctrl+Shift+F10");
    QString exportDisplayName_;
    WavEncoding encoding_ = WavEncoding::Pcm16;
    bool saving_ = false;
    bool startOnLaunch_ = true;
};

} // namespace djv
