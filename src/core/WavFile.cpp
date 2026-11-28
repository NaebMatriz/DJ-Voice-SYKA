#include "core/WavFile.h"

#include <QDataStream>
#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace djv {

namespace {

constexpr quint16 kFormatPcm = 1;
constexpr quint16 kFormatFloat = 3;
constexpr quint16 kFormatExtensible = 0xFFFE;

void writeSamples(QDataStream& stream, const PcmBuffer& buffer, WavEncoding encoding)
{
    const auto& samples = buffer.samples;
    switch (encoding) {
    case WavEncoding::Pcm16:
        for (float sample : samples) {
            const auto value = static_cast<qint16>(
                std::lrint(std::clamp(static_cast<double>(sample), -1.0, 1.0) * 32767.0));
            stream << value;
        }
        break;
    case WavEncoding::Pcm24:
        for (float sample : samples) {
            const qint32 value = static_cast<qint32>(
                std::lrint(std::clamp(static_cast<double>(sample), -1.0, 1.0) * 8388607.0));
            stream << static_cast<quint8>(value & 0xFF);
            stream << static_cast<quint8>((value >> 8) & 0xFF);
            stream << static_cast<quint8>((value >> 16) & 0xFF);
        }
        break;
    case WavEncoding::Float32:
        for (float sample : samples)
            stream << sample;
        break;
    }
}

int bitsPerSample(WavEncoding encoding)
{
    switch (encoding) {
    case WavEncoding::Pcm16:
        return 16;
    case WavEncoding::Pcm24:
        return 24;
    case WavEncoding::Float32:
        return 32;
    }
    return 16;
}

} // namespace

QString wavEncodingName(WavEncoding encoding)
{
    switch (encoding) {
    case WavEncoding::Pcm16:
        return QStringLiteral("PCM 16-bit");
    case WavEncoding::Pcm24:
        return QStringLiteral("PCM 24-bit");
    case WavEncoding::Float32:
        return QStringLiteral("Float 32-bit");
    }
    return QStringLiteral("PCM 16-bit");
}

bool writeWav(const QString& path, const PcmBuffer& buffer, WavEncoding encoding, QString* error)
{
    if (path.isEmpty()) {
        if (error)
            *error = QStringLiteral("No output path given.");
        return false;
    }
    if (buffer.format.channels <= 0 || buffer.format.sampleRate <= 0) {
        if (error)
            *error = QStringLiteral("Invalid audio format.");
        return false;
    }

    const int bits = bitsPerSample(encoding);
    const quint16 channels = static_cast<quint16>(buffer.format.channels);
    const quint16 blockAlign = static_cast<quint16>(channels * bits / 8);
    const quint32 sampleRate = static_cast<quint32>(buffer.format.sampleRate);
    const quint32 byteRate = sampleRate * blockAlign;
    const quint64 dataBytes = static_cast<quint64>(buffer.samples.size()) * bits / 8;

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error)
            *error = QStringLiteral("Cannot open %1: %2").arg(path, file.errorString());
        return false;
    }

    QDataStream stream(&file);
    stream.setByteOrder(QDataStream::LittleEndian);
    stream.setFloatingPointPrecision(QDataStream::SinglePrecision);

    file.write("RIFF", 4);
    stream << static_cast<quint32>(36 + dataBytes);
    file.write("WAVE", 4);
    file.write("fmt ", 4);
    stream << static_cast<quint32>(16);
    stream << static_cast<quint16>(encoding == WavEncoding::Float32 ? kFormatFloat : kFormatPcm);
    stream << channels;
    stream << sampleRate;
    stream << byteRate;
    stream << blockAlign;
    stream << static_cast<quint16>(bits);
    file.write("data", 4);
    stream << static_cast<quint32>(dataBytes);

    writeSamples(stream, buffer, encoding);

    stream.setByteOrder(QDataStream::LittleEndian); // keep stream state explicit
    file.flush();
    if (file.error() != QFileDevice::NoError) {
        if (error)
            *error = QStringLiteral("Failed writing %1: %2").arg(path, file.errorString());
        return false;
    }
    return true;
}

bool readWav(const QString& path, PcmBuffer* buffer, QString* error)
{
    if (buffer == nullptr)
        return false;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("Cannot open %1: %2").arg(path, file.errorString());
        return false;
    }
    const QByteArray head = file.read(12);
    if (head.size() < 12 || !head.startsWith("RIFF") || !head.mid(8, 4).startsWith("WAVE")) {
        if (error)
            *error = QStringLiteral("%1 is not a RIFF/WAVE file.").arg(QFileInfo(path).fileName());
        return false;
    }

    quint16 formatTag = 0;
    quint16 channels = 0;
    quint32 sampleRate = 0;
    quint16 bits = 0;
    QByteArray data;

    while (!file.atEnd()) {
        const QByteArray chunkHeader = file.read(8);
        if (chunkHeader.size() < 8)
            break;
        QDataStream headerStream(chunkHeader);
        headerStream.setByteOrder(QDataStream::LittleEndian);
        char id[4] = {};
        quint32 chunkSize = 0;
        headerStream.readRawData(id, 4);
        headerStream >> chunkSize;
        const QByteArray idBytes(id, 4);

        if (idBytes == "fmt ") {
            const QByteArray payload = file.read(chunkSize);
            QDataStream fmtStream(payload);
            fmtStream.setByteOrder(QDataStream::LittleEndian);
            quint16 blockAlign = 0;
            quint32 byteRate = 0;
            fmtStream >> formatTag >> channels >> sampleRate >> byteRate >> blockAlign >> bits;
            if (formatTag == kFormatExtensible && payload.size() >= 40) {
                fmtStream.skipRawData(8); // cbSize + valid bits per sample
                fmtStream.skipRawData(4); // channel mask
                quint16 subFormat = 0;
                fmtStream >> subFormat;
                formatTag = subFormat;
            }
        } else if (idBytes == "data") {
            data = file.read(chunkSize);
        } else {
            file.seek(file.pos() + chunkSize);
        }
        if (chunkSize % 2 == 1)
            file.seek(file.pos() + 1);
    }

    if (channels == 0 || sampleRate == 0 || data.isEmpty()) {
        if (error)
            *error = QStringLiteral("%1 has no readable audio data.").arg(QFileInfo(path).fileName());
        return false;
    }
    if (formatTag != kFormatPcm && formatTag != kFormatFloat) {
        if (error)
            *error = QStringLiteral("%1 uses an unsupported encoding (format %2).")
                         .arg(QFileInfo(path).fileName())
                         .arg(formatTag);
        return false;
    }

    PcmBuffer parsed;
    parsed.format.sampleRate = static_cast<int>(sampleRate);
    parsed.format.channels = static_cast<int>(channels);

    const int bytesPerSample = bits / 8;
    const size_t sampleCount = data.size() / static_cast<size_t>(std::max(bytesPerSample, 1));
    parsed.samples.resize(sampleCount);

    const auto* raw = reinterpret_cast<const unsigned char*>(data.constData());
    const bool isFloat = formatTag == kFormatFloat;
    for (size_t i = 0; i < sampleCount; ++i) {
        float value = 0.0f;
        if (isFloat) {
            float f = 0.0f;
            std::memcpy(&f, raw + i * 4, 4);
            value = f;
        } else if (bits == 16) {
            qint16 s = 0;
            std::memcpy(&s, raw + i * 2, 2);
            value = static_cast<float>(s) / 32768.0f;
        } else if (bits == 24) {
            const unsigned char* p = raw + i * 3;
            qint32 s = static_cast<qint32>(p[0] | (p[1] << 8) | (p[2] << 16));
            if (s & 0x800000)
                s |= ~0xFFFFFF;
            value = static_cast<float>(s) / 8388608.0f;
        } else if (bits == 32) {
            qint32 s = 0;
            std::memcpy(&s, raw + i * 4, 4);
            value = static_cast<float>(s) / 2147483648.0f;
        } else {
            if (error)
                *error = QStringLiteral("%1 uses %2-bit samples, which DJ Voice cannot read.")
                             .arg(QFileInfo(path).fileName())
                             .arg(bits);
            return false;
        }
        parsed.samples[i] = value;
    }

    *buffer = std::move(parsed);
    return true;
}

} // namespace djv
