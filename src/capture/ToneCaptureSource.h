#pragma once

#include "capture/CaptureSource.h"

#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

namespace djv {

/// Portable stand-in for WASAPI used on non-Windows builds and in CI.
///
/// It produces a deterministic 440 Hz stereo tone with a short pause every
/// two seconds so the buffer, hotkey save and editor can be exercised without
/// a real loopback device. It is reported as a development source in the UI.
class ToneCaptureSource final : public CaptureSource
{
public:
    static constexpr int kSampleRate = 48000;
    static constexpr int kChannels = 2;

    ToneCaptureSource();
    ~ToneCaptureSource() override;

    QString id() const override;
    QString displayName() const override;
    AudioFormat format() const override;
    bool isRunning() const override;

    bool start(QString* error) override;
    void stop() override;

private:
    void threadMain();

    std::thread thread_;
    std::atomic<bool> running_{false};
    std::atomic<bool> stopRequested_{false};
    double phase_ = 0.0;
    int64_t producedFrames_ = 0;
};

} // namespace djv
