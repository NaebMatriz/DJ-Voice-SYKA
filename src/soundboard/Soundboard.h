#pragma once

#include "library/Database.h"

#include <QHash>
#include <QObject>
#include <QString>

#include <memory>

class QAudioOutput;
class QMediaPlayer;

namespace djv {

/// Plays samples with overlapping voices, as a soundboard needs.
class Soundboard : public QObject
{
    Q_OBJECT

public:
    explicit Soundboard(QObject* parent = nullptr);
    ~Soundboard() override;

    bool playFile(qint64 sampleId, const QString& path, QString* error = nullptr);
    void stopAll();
    void stop(qint64 sampleId);

    int activeVoices() const;
    bool isPlaying(qint64 sampleId) const;

    void setVolume(float volume); ///< 0.0 .. 1.0
    float volume() const;

signals:
    void voicesChanged();

private:
    struct Voice;
    void retire(Voice* voice);

    QVector<Voice*> voices_;
    float volume_ = 0.9f;
};

} // namespace djv
