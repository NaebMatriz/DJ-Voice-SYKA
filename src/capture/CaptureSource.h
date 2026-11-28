#pragma once

#include "core/AudioTypes.h"

#include <QString>

#include <functional>

namespace djv {

struct CaptureDeviceInfo {
    QString id;
    QString name;
    QString description; ///< e.g. "Speakers (Realtek) - loopback"
};

/// A running audio source that hands frames to a sink callback.
///
/// start() returns once the device is running; the sink is then invoked from
/// the capture thread, so implementations must not touch Qt GUI objects from
/// it. stop() is synchronous and safe to call from any thread.
class CaptureSource
{
public:
    using FrameSink = std::function<void(const float* interleaved, int64_t frames)>;

    virtual ~CaptureSource() = default;

    virtual QString id() const = 0;
    virtual QString displayName() const = 0;
    virtual AudioFormat format() const = 0;
    virtual bool isRunning() const = 0;

    void setSink(FrameSink sink) { sink_ = std::move(sink); }

    virtual bool start(QString* error) = 0;
    virtual void stop() = 0;

protected:
    void deliver(const float* interleaved, int64_t frames)
    {
        if (sink_ && frames > 0)
            sink_(interleaved, frames);
    }
    void deliverSilence(int64_t frames)
    {
        if (sink_ && frames > 0)
            sink_(nullptr, frames);
    }

private:
    FrameSink sink_;
};

} // namespace djv
