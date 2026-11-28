#pragma once

#include "core/AudioTypes.h"

#include <cstdint>
#include <mutex>
#include <vector>

namespace djv {

/// Fixed-capacity circular buffer of interleaved float32 frames.
///
/// The capture thread writes with push(), the GUI thread reads with
/// readLast(). All entry points are internally synchronised, so the copy
/// handed to the export thread is always a consistent snapshot.
class RingBuffer
{
public:
    explicit RingBuffer(AudioFormat format = {}, double capacitySeconds = 5.0);

    AudioFormat format() const;
    /// Switches to another sample rate/channel layout; contents are dropped
    /// because the old frames no longer describe the same signal.
    void setFormat(AudioFormat format);
    void setCapacitySeconds(double seconds);
    double capacitySeconds() const;

    int64_t capacityFrames() const;
    int64_t availableFrames() const;
    uint64_t totalFramesPushed() const;

    /// Appends interleaved frames. If `frames` exceeds the capacity only the
    /// newest frames are kept.
    void push(const float* interleaved, int64_t frames);
    /// Appends silence, used when a device delivers a silent packet.
    void pushSilence(int64_t frames);

    /// Copies the newest `frames` frames (clamped to what is available) into
    /// `out`. Returns false and clears `out` when nothing is buffered.
    bool readLast(int64_t frames, PcmBuffer* out) const;

    /// Peak absolute level of the newest ~20 ms, for the level meter.
    float recentPeak() const;

    void clear();

private:
    void allocateLocked(int64_t frames);

    mutable std::mutex mutex_;
    AudioFormat format_;
    double capacitySeconds_ = 5.0;
    int64_t capacity_ = 0;
    std::vector<float> data_;
    int64_t writePos_ = 0; ///< index of the next frame to overwrite
    int64_t filled_ = 0;   ///< valid frames currently buffered
    uint64_t totalFrames_ = 0;
};

} // namespace djv
