#pragma once

#include <cstdint>
#include <vector>

namespace djv {

/// Description of an interleaved float32 PCM stream.
struct AudioFormat {
    int sampleRate = 48000;
    int channels = 2;

    bool operator==(const AudioFormat& other) const = default;

    bool isValid() const { return sampleRate > 0 && channels > 0; }
};

/// A self-contained block of interleaved float32 samples.
///
/// Samples are stored as float in the range [-1.0, 1.0]; values outside that
/// range are clipped when they are written to a file.
struct PcmBuffer {
    AudioFormat format;
    std::vector<float> samples;

    int64_t frames() const
    {
        return format.channels > 0 ? static_cast<int64_t>(samples.size()) / format.channels : 0;
    }

    int64_t durationMs() const
    {
        return format.sampleRate > 0 ? frames() * 1000 / format.sampleRate : 0;
    }

    bool empty() const { return samples.empty(); }

    void clear()
    {
        samples.clear();
        samples.shrink_to_fit();
    }
};

} // namespace djv
