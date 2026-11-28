#pragma once

#include "core/AudioTypes.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace djv {

/// Offline edits used by the editor. All functions operate in place on
/// interleaved float32 samples and clamp to [-1, 1] where needed.
namespace audio {

inline void normalize(PcmBuffer& buffer, float targetPeak = 1.0f)
{
    float peak = 0.0f;
    for (float sample : buffer.samples)
        peak = std::max(peak, std::fabs(sample));
    if (peak <= 1e-6f)
        return;
    const float gain = targetPeak / peak;
    for (float& sample : buffer.samples)
        sample = std::clamp(sample * gain, -1.0f, 1.0f);
}

inline void fade(PcmBuffer& buffer, int64_t fadeFrames, bool fadeIn, bool fadeOut)
{
    const int64_t frames = buffer.frames();
    const int64_t span = std::clamp<int64_t>(fadeFrames, 0, frames / 2);
    if (span <= 0 || buffer.format.channels <= 0)
        return;
    const int64_t channels = buffer.format.channels;

    if (fadeIn) {
        for (int64_t f = 0; f < span; ++f) {
            const float gain = static_cast<float>(f) / static_cast<float>(span);
            for (int64_t c = 0; c < channels; ++c)
                buffer.samples[static_cast<size_t>(f * channels + c)] *= gain;
        }
    }
    if (fadeOut) {
        for (int64_t f = 0; f < span; ++f) {
            const float gain = static_cast<float>(f) / static_cast<float>(span);
            const int64_t frame = frames - 1 - f;
            for (int64_t c = 0; c < channels; ++c)
                buffer.samples[static_cast<size_t>(frame * channels + c)] *= gain;
        }
    }
}

/// Keeps frames [startFrame, endFrame) as a new buffer (half-open range).
inline PcmBuffer slice(const PcmBuffer& buffer, int64_t startFrame, int64_t endFrame)
{
    PcmBuffer out;
    out.format = buffer.format;
    const int64_t frames = buffer.frames();
    startFrame = std::clamp<int64_t>(startFrame, 0, frames);
    endFrame = std::clamp<int64_t>(endFrame, startFrame, frames);
    const int64_t channels = buffer.format.channels;
    if (channels <= 0 || endFrame <= startFrame)
        return out;
    out.samples.assign(buffer.samples.begin() + static_cast<ptrdiff_t>(startFrame * channels),
                       buffer.samples.begin() + static_cast<ptrdiff_t>(endFrame * channels));
    return out;
}

/// Applies a short linear fade to the first/last 5 ms to avoid clicks when a
/// slice is cut mid-waveform.
inline void declick(PcmBuffer& buffer)
{
    const int64_t rampFrames = std::max<int64_t>(1, buffer.format.sampleRate / 200);
    fade(buffer, rampFrames, true, true);
}

inline float peak(const PcmBuffer& buffer)
{
    float result = 0.0f;
    for (float sample : buffer.samples)
        result = std::max(result, std::fabs(sample));
    return result;
}

} // namespace audio
} // namespace djv
