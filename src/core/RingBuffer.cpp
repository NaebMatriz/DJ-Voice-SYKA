#include "core/RingBuffer.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace djv {

namespace {

int64_t framesForSeconds(double seconds, int sampleRate)
{
    if (!(seconds > 0.0) || sampleRate <= 0)
        return 0;
    return static_cast<int64_t>(std::llround(seconds * static_cast<double>(sampleRate)));
}

int64_t wrapIndex(int64_t index, int64_t capacity)
{
    const int64_t wrapped = index % capacity;
    return wrapped < 0 ? wrapped + capacity : wrapped;
}

} // namespace

RingBuffer::RingBuffer(AudioFormat format, double capacitySeconds)
{
    std::lock_guard lock(mutex_);
    format_ = format;
    capacitySeconds_ = capacitySeconds > 0.0 ? capacitySeconds : 5.0;
    allocateLocked(framesForSeconds(capacitySeconds_, format_.sampleRate));
}

AudioFormat RingBuffer::format() const
{
    std::lock_guard lock(mutex_);
    return format_;
}

void RingBuffer::setFormat(AudioFormat format)
{
    std::lock_guard lock(mutex_);
    if (format == format_)
        return;
    format_ = format;
    allocateLocked(framesForSeconds(capacitySeconds_, format_.sampleRate));
    totalFrames_ = 0;
}

void RingBuffer::setCapacitySeconds(double seconds)
{
    if (!(seconds > 0.0))
        return;
    std::lock_guard lock(mutex_);
    capacitySeconds_ = seconds;
    allocateLocked(framesForSeconds(capacitySeconds_, format_.sampleRate));
}

double RingBuffer::capacitySeconds() const
{
    std::lock_guard lock(mutex_);
    return capacitySeconds_;
}

void RingBuffer::allocateLocked(int64_t frames)
{
    capacity_ = std::max<int64_t>(frames, 1);
    const size_t channelCount = static_cast<size_t>(std::max(format_.channels, 1));
    data_.assign(static_cast<size_t>(capacity_) * channelCount, 0.0f);
    writePos_ = 0;
    filled_ = 0;
}

int64_t RingBuffer::capacityFrames() const
{
    std::lock_guard lock(mutex_);
    return capacity_;
}

int64_t RingBuffer::availableFrames() const
{
    std::lock_guard lock(mutex_);
    return filled_;
}

uint64_t RingBuffer::totalFramesPushed() const
{
    std::lock_guard lock(mutex_);
    return totalFrames_;
}

void RingBuffer::push(const float* interleaved, int64_t frames)
{
    if (interleaved == nullptr || frames <= 0)
        return;

    std::lock_guard lock(mutex_);
    const int64_t channels = format_.channels;
    if (channels <= 0 || capacity_ <= 0)
        return;

    if (frames >= capacity_) {
        interleaved += (frames - capacity_) * channels;
        frames = capacity_;
        writePos_ = 0;
        filled_ = 0;
    }

    const float* src = interleaved;
    int64_t remaining = frames;
    while (remaining > 0) {
        const int64_t chunk = std::min(remaining, capacity_ - writePos_);
        std::memcpy(&data_[static_cast<size_t>(writePos_ * channels)], src,
                    static_cast<size_t>(chunk * channels) * sizeof(float));
        writePos_ = wrapIndex(writePos_ + chunk, capacity_);
        filled_ = std::min(capacity_, filled_ + chunk);
        src += chunk * channels;
        remaining -= chunk;
    }
    totalFrames_ += static_cast<uint64_t>(frames);
}

void RingBuffer::pushSilence(int64_t frames)
{
    if (frames <= 0)
        return;

    std::lock_guard lock(mutex_);
    const int64_t channels = format_.channels;
    if (channels <= 0 || capacity_ <= 0)
        return;

    if (frames >= capacity_) {
        frames = capacity_;
        writePos_ = 0;
        filled_ = 0;
    }

    int64_t remaining = frames;
    while (remaining > 0) {
        const int64_t chunk = std::min(remaining, capacity_ - writePos_);
        std::fill_n(&data_[static_cast<size_t>(writePos_ * channels)],
                    static_cast<size_t>(chunk * channels), 0.0f);
        writePos_ = wrapIndex(writePos_ + chunk, capacity_);
        filled_ = std::min(capacity_, filled_ + chunk);
        remaining -= chunk;
    }
    totalFrames_ += static_cast<uint64_t>(frames);
}

bool RingBuffer::readLast(int64_t frames, PcmBuffer* out) const
{
    if (out == nullptr)
        return false;

    std::lock_guard lock(mutex_);
    const int64_t channels = format_.channels;
    out->format = format_;
    out->samples.clear();

    frames = std::clamp<int64_t>(frames, 0, filled_);
    if (frames <= 0 || channels <= 0)
        return false;

    out->samples.resize(static_cast<size_t>(frames * channels));
    int64_t pos = wrapIndex(writePos_ - frames, capacity_);
    int64_t remaining = frames;
    float* dst = out->samples.data();
    while (remaining > 0) {
        const int64_t chunk = std::min(remaining, capacity_ - pos);
        std::memcpy(dst, &data_[static_cast<size_t>(pos * channels)],
                    static_cast<size_t>(chunk * channels) * sizeof(float));
        pos = wrapIndex(pos + chunk, capacity_);
        dst += chunk * channels;
        remaining -= chunk;
    }
    return true;
}

float RingBuffer::recentPeak() const
{
    std::lock_guard lock(mutex_);
    const int64_t channels = format_.channels;
    const int64_t span = std::min<int64_t>(filled_, std::max<int64_t>(1, format_.sampleRate / 50));
    if (span <= 0 || channels <= 0)
        return 0.0f;

    int64_t pos = wrapIndex(writePos_ - span, capacity_);
    float peak = 0.0f;
    for (int64_t frame = 0; frame < span; ++frame) {
        const size_t base = static_cast<size_t>(pos * channels);
        for (int64_t ch = 0; ch < channels; ++ch)
            peak = std::max(peak, std::fabs(data_[base + static_cast<size_t>(ch)]));
        pos = wrapIndex(pos + 1, capacity_);
    }
    return peak;
}

void RingBuffer::clear()
{
    std::lock_guard lock(mutex_);
    std::fill(data_.begin(), data_.end(), 0.0f);
    writePos_ = 0;
    filled_ = 0;
    totalFrames_ = 0;
}

} // namespace djv
