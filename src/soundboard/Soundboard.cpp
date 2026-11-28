#include "soundboard/Soundboard.h"

#include <QAudioOutput>
#include <QFileInfo>
#include <QMediaPlayer>
#include <QTimer>
#include <QUrl>

#include <algorithm>

namespace djv {

struct Soundboard::Voice {
    QMediaPlayer* player = nullptr;
    QAudioOutput* output = nullptr;
    qint64 sampleId = -1;
    QTimer* timeout = nullptr;
};

namespace {
constexpr int kMaxVoices = 12;
constexpr int kMaxVoiceMs = 5 * 60 * 1000;
} // namespace

Soundboard::Soundboard(QObject* parent)
    : QObject(parent)
{
}

Soundboard::~Soundboard()
{
    stopAll();
}

bool Soundboard::playFile(qint64 sampleId, const QString& path, QString* error)
{
    if (!QFileInfo::exists(path)) {
        if (error)
            *error = QStringLiteral("The audio file is missing.");
        return false;
    }
    if (voices_.size() >= kMaxVoices) {
        if (error)
            *error = QStringLiteral("Too many sounds playing at once. Stop some first.");
        return false;
    }

    auto* voice = new Voice;
    voice->sampleId = sampleId;
    voice->output = new QAudioOutput(this);
    voice->output->setVolume(volume_);
    voice->player = new QMediaPlayer(this);
    voice->player->setAudioOutput(voice->output);
    voice->player->setSource(QUrl::fromLocalFile(path));

    // MediaPlayer is asynchronous; a file the decoder rejects ends in an
    // error state and is retired below.
    connect(voice->player, &QMediaPlayer::errorOccurred, this,
            [this, voice](QMediaPlayer::Error, const QString&) { retire(voice); });

    voice->timeout = new QTimer(this);
    voice->timeout->setSingleShot(true);
    connect(voice->timeout, &QTimer::timeout, this, [this, voice] { retire(voice); });

    voices_.append(voice);
    voice->player->play();
    voice->timeout->start(kMaxVoiceMs);
    emit voicesChanged();
    return true;
}

void Soundboard::stopAll()
{
    const auto voices = voices_;
    for (Voice* voice : voices)
        retire(voice);
    emit voicesChanged();
}

void Soundboard::stop(qint64 sampleId)
{
    const auto voices = voices_;
    for (Voice* voice : voices) {
        if (voice->sampleId == sampleId)
            retire(voice);
    }
    emit voicesChanged();
}

int Soundboard::activeVoices() const
{
    return voices_.size();
}

bool Soundboard::isPlaying(qint64 sampleId) const
{
    for (const Voice* voice : voices_) {
        if (voice->sampleId == sampleId)
            return true;
    }
    return false;
}

void Soundboard::setVolume(float volume)
{
    volume_ = std::clamp(volume, 0.0f, 1.0f);
    for (Voice* voice : voices_)
        voice->output->setVolume(volume_);
}

float Soundboard::volume() const
{
    return volume_;
}

void Soundboard::retire(Voice* voice)
{
    if (voice == nullptr || !voices_.removeOne(voice))
        return;
    if (voice->timeout != nullptr) {
        voice->timeout->stop();
        voice->timeout->deleteLater();
    }
    voice->player->stop();
    voice->player->setSource(QUrl());
    voice->player->deleteLater();
    voice->output->deleteLater();
    delete voice;
    emit voicesChanged();
}

} // namespace djv
