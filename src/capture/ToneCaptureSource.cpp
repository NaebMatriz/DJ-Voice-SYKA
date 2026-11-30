#include "capture/ToneCaptureSource.h"

#include "capture/CaptureFactory.h"
#include "i18n/Translator.h"

#include <QStringList>

#include <chrono>
#include <cmath>
#include <vector>

namespace djv {

namespace {
constexpr double kTwoPi = 6.283185307179586;
}

ToneCaptureSource::ToneCaptureSource() = default;

ToneCaptureSource::~ToneCaptureSource()
{
    stop();
}

QString ToneCaptureSource::id() const
{
    return QStringLiteral("dev-tone");
}

QString ToneCaptureSource::displayName() const
{
    return QStringLiteral("Development tone (no system audio on this platform)");
}

AudioFormat ToneCaptureSource::format() const
{
    return AudioFormat{kSampleRate, kChannels};
}

bool ToneCaptureSource::isRunning() const
{
    return running_.load();
}

bool ToneCaptureSource::start(QString* error)
{
    Q_UNUSED(error);
    if (running_.load())
        return true;
    if (thread_.joinable())
        stop();
    stopRequested_.store(false);
    thread_ = std::thread(&ToneCaptureSource::threadMain, this);
    running_.store(true);
    return true;
}

void ToneCaptureSource::stop()
{
    stopRequested_.store(true);
    if (thread_.joinable())
        thread_.join();
    running_.store(false);
}

void ToneCaptureSource::threadMain()
{
    constexpr int64_t blockFrames = kSampleRate / 100; // 10 ms
    std::vector<float> block(static_cast<size_t>(blockFrames * kChannels), 0.0f);
    const double step = kTwoPi * 440.0 / kSampleRate;

    while (!stopRequested_.load()) {
        for (int64_t frame = 0; frame < blockFrames; ++frame) {
            const int64_t absolute = producedFrames_ + frame;
            const bool quiet = (absolute / (kSampleRate * 2)) % 3 == 2;
            const double envelope = quiet ? 0.0 : 0.18 * (0.55 + 0.45 * std::sin(kTwoPi * 0.7
                                                                                 * absolute / kSampleRate));
            const float value = static_cast<float>(envelope * std::sin(phase_));
            phase_ += step;
            if (phase_ > kTwoPi)
                phase_ -= kTwoPi;
            block[static_cast<size_t>(frame * kChannels)] = value;
            block[static_cast<size_t>(frame * kChannels + 1)] = value * 0.85f;
        }
        producedFrames_ += blockFrames;
        deliver(block.data(), blockFrames);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    running_.store(false);
}

// The platform-level factory lives in WasapiCapture.cpp on Windows. Defining it
// here as well made the linker keep whichever definition it met first, so the
// shipped Windows build could end up on the synthetic tone instead of WASAPI.
#ifndef _WIN32

QVector<CaptureDeviceInfo> listCaptureDevices(QString* error)
{
    Q_UNUSED(error);
    QVector<CaptureDeviceInfo> devices;
    devices.append(CaptureDeviceInfo{QStringLiteral("dev-tone"),
                                     QStringLiteral("Development tone"),
                                     QStringLiteral("Synthetic 440 Hz signal for testing")});
    return devices;
}

QVector<CaptureDeviceInfo> listCaptureWindows(QString* error)
{
    Q_UNUSED(error);
    return {};
}

std::unique_ptr<CaptureSource> createCaptureSource(const QString& deviceId, QString* error)
{
    Q_UNUSED(deviceId);
    Q_UNUSED(error);
    return std::make_unique<ToneCaptureSource>();
}

bool captureBackendIsNative()
{
    return false;
}

QString captureBackendName()
{
    return T(QStringLiteral("Development tone generator (build without WASAPI)"));
}

#endif // !_WIN32

} // namespace djv
