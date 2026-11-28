#pragma once

#include "core/AudioTypes.h"
#include "core/WavFile.h"
#include "library/Database.h"

#include <QObject>
#include <QString>

#include <optional>

namespace djv {

/// Owns the sample folder and the metadata database. All methods run on the
/// thread that created the object (the GUI thread); the audio export itself
/// happens in the worker before the result is handed back here.
class SampleLibrary : public QObject
{
    Q_OBJECT

public:
    explicit SampleLibrary(QObject* parent = nullptr);
    ~SampleLibrary() override;

    bool open(const QString& databasePath, const QString& samplesDirectory,
              QString* error = nullptr);
    bool isOpen() const;

    QString samplesDirectory() const;
    QString databasePath() const;

    QVector<SampleRecord> samples(const QString& search = QString(),
                                  SampleSort sort = SampleSort::NewestFirst) const;
    SampleRecord sample(qint64 id) const;
    QStringList categories() const;

    /// Writes `buffer` into the library folder and registers it. `preferredName`
    /// is used as the display name; the file name is derived from the time.
    std::optional<SampleRecord> saveCapture(const PcmBuffer& buffer, WavEncoding encoding,
                                            const QString& preferredName = QString(),
                                            QString* error = nullptr);

    std::optional<SampleRecord> importFile(const QString& filePath, QString* error = nullptr);

    /// Registers a WAV file that already exists in the library folder (used by
    /// the background capture export, which writes the file off the GUI thread).
    std::optional<SampleRecord> registerAudioFile(const QString& filePath,
                                                  const QString& displayName,
                                                  const QString& category = QStringLiteral("Captured"),
                                                  QString* error = nullptr);

    bool rename(qint64 id, const QString& name, QString* error = nullptr);
    bool setCategory(qint64 id, const QString& category, QString* error = nullptr);
    bool setFavorite(qint64 id, bool favorite, QString* error = nullptr);
    /// Removes the database row and the audio file when it lives inside the
    /// library folder.
    bool remove(qint64 id, QString* error = nullptr);

    bool setBinding(const QString& hotkey, qint64 sampleId, QString* error = nullptr);
    bool clearBinding(const QString& hotkey, QString* error = nullptr);
    QHash<QString, qint64> bindings() const;

    /// Loads the audio for playback or editing. Returns false with an error
    /// when the file has disappeared or uses an unsupported encoding.
    bool loadAudio(const SampleRecord& record, PcmBuffer* buffer, QString* error = nullptr) const;

signals:
    void changed();

private:
    bool registerFile(const QString& filePath, const QString& displayName,
                      const QString& category, SampleRecord* out, QString* error);

    Database database_;
    QString samplesDirectory_;
    QString databasePath_;
};

} // namespace djv
