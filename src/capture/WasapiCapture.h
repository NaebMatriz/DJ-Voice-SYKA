#pragma once

#include "capture/CaptureSource.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <thread>

namespace djv {

/// WASAPI loopback capture of a render (playback) endpoint.
///
/// The class opens the device, renders its shared-mode mix format into
/// interleaved float32 and pushes every packet into the frame sink. All COM
/// work happens on a dedicated capture thread.
class WasapiLoopback final : public CaptureSource
{
public:
    explicit WasapiLoopback(QString deviceId);
    ~WasapiLoopback() override;

    QString id() const override;
    QString displayName() const override;
    AudioFormat format() const override;
    bool isRunning() const override;

    bool start(QString* error) override;
    void stop() override;

private:
    void threadMain();
    void publishError(const QString& message);

    QString deviceId_;
    QString displayName_ = QStringLiteral("System audio");

    struct Shared;
    std::shared_ptr<Shared> shared_;
    std::thread thread_;
    std::atomic<bool> running_{false};
    std::atomic<bool> stopRequested_{false};
};

/// WASAPI process loopback: captures the audio of one application together
/// with its child processes, ignoring everything else on the machine.
/// Requires Windows 10 2004 or newer.
class WasapiProcessLoopback final : public CaptureSource
{
public:
    WasapiProcessLoopback(qint64 processId, QString displayName);
    ~WasapiProcessLoopback() override;

    QString id() const override;
    QString displayName() const override;
    AudioFormat format() const override;
    bool isRunning() const override;

    bool start(QString* error) override;
    void stop() override;

private:
    void threadMain();
    void publishError(const QString& message);

    qint64 processId_ = 0;
    QString displayName_;
    QString sourceId_;

    struct Shared;
    std::shared_ptr<Shared> shared_;
    std::thread thread_;
    std::atomic<bool> running_{false};
    std::atomic<bool> stopRequested_{false};
};

} // namespace djv
