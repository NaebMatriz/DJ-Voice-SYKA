#pragma once

#include "core/AudioTypes.h"

#include <QString>

namespace djv {

enum class WavEncoding {
    Pcm16,
    Pcm24,
    Float32,
};

QString wavEncodingName(WavEncoding encoding);

/// Writes `buffer` as a RIFF/WAVE file. Returns false and fills `error`
/// when the file cannot be written.
bool writeWav(const QString& path, const PcmBuffer& buffer, WavEncoding encoding,
              QString* error = nullptr);

/// Reads PCM16, PCM24, PCM32 and IEEE float32 WAV files. Other encodings
/// (including compressed files) are rejected with a readable error.
bool readWav(const QString& path, PcmBuffer* buffer, QString* error = nullptr);

} // namespace djv
