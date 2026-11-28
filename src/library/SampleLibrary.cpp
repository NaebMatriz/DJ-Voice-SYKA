#include "library/SampleLibrary.h"

#include "core/SampleNaming.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace djv {

SampleLibrary::SampleLibrary(QObject* parent)
    : QObject(parent)
{
}

SampleLibrary::~SampleLibrary() = default;

bool SampleLibrary::open(const QString& databasePath, const QString& samplesDirectory,
                         QString* error)
{
    samplesDirectory_ = samplesDirectory;
    if (!QDir().mkpath(samplesDirectory_)) {
        if (error)
            *error = QStringLiteral("Cannot create the sample folder %1").arg(samplesDirectory_);
        return false;
    }
    if (!database_.open(databasePath, error))
        return false;
    databasePath_ = databasePath;
    emit changed();
    return true;
}

bool SampleLibrary::isOpen() const
{
    return database_.isOpen();
}

QString SampleLibrary::samplesDirectory() const
{
    return samplesDirectory_;
}

QString SampleLibrary::databasePath() const
{
    return databasePath_;
}

QVector<SampleRecord> SampleLibrary::samples(const QString& search, SampleSort sort) const
{
    return database_.samples(search, sort);
}

SampleRecord SampleLibrary::sample(qint64 id) const
{
    return database_.sample(id);
}

QStringList SampleLibrary::categories() const
{
    return database_.categories();
}

std::optional<SampleRecord> SampleLibrary::saveCapture(const PcmBuffer& buffer,
                                                       WavEncoding encoding,
                                                       const QString& preferredName,
                                                       QString* error)
{
    if (buffer.empty()) {
        if (error)
            *error = QStringLiteral("Nothing was captured yet.");
        return std::nullopt;
    }

    const QDateTime now = QDateTime::currentDateTime();
    const QString baseName = formatSampleName(now);
    const QString filePath = uniqueFilePath(QDir(samplesDirectory_), baseName);
    if (!writeWav(filePath, buffer, encoding, error))
        return std::nullopt;

    const QString displayName = preferredName.trimmed().isEmpty() ? baseName : preferredName.trimmed();
    SampleRecord record;
    if (!registerFile(filePath, displayName, QStringLiteral("Captured"), &record, error)) {
        QFile::remove(filePath);
        return std::nullopt;
    }
    emit changed();
    return record;
}

std::optional<SampleRecord> SampleLibrary::importFile(const QString& filePath, QString* error)
{
    PcmBuffer buffer;
    if (!readWav(filePath, &buffer, error))
        return std::nullopt;

    const QFileInfo source(filePath);
    const QString baseName = source.completeBaseName();

    if (QFileInfo(source.absolutePath()).absolutePath()
        == QFileInfo(samplesDirectory_).absolutePath()) {
        // Already inside the library folder: register the existing file.
        SampleRecord existing;
        if (!registerFile(source.absoluteFilePath(), baseName, QStringLiteral("Imported"),
                          &existing, error))
            return std::nullopt;
        emit changed();
        return existing;
    }

    const QString target = uniqueFilePath(QDir(samplesDirectory_), baseName);
    if (!QFile::copy(source.absoluteFilePath(), target)) {
        if (error)
            *error = QStringLiteral("Cannot copy %1 into the library.").arg(source.fileName());
        return std::nullopt;
    }

    SampleRecord record;
    if (!registerFile(target, baseName, QStringLiteral("Imported"), &record, error)) {
        QFile::remove(target);
        return std::nullopt;
    }
    emit changed();
    return record;
}

std::optional<SampleRecord> SampleLibrary::registerAudioFile(const QString& filePath,
                                                             const QString& displayName,
                                                             const QString& category,
                                                             QString* error)
{
    SampleRecord record;
    if (!registerFile(filePath, displayName, category, &record, error))
        return std::nullopt;
    emit changed();
    return record;
}

bool SampleLibrary::registerFile(const QString& filePath, const QString& displayName,
                                 const QString& category, SampleRecord* out, QString* error)
{
    PcmBuffer buffer;
    if (!readWav(filePath, &buffer, error))
        return false;

    SampleRecord record;
    record.name = displayName;
    record.path = QFileInfo(filePath).absoluteFilePath();
    record.category = category;
    record.durationMs = buffer.durationMs();
    record.sampleRate = buffer.format.sampleRate;
    record.channels = buffer.format.channels;
    record.createdAt = QDateTime::currentDateTime();

    const qint64 id = database_.insertSample(record, error);
    if (id < 0)
        return false;
    record.id = id;
    if (out)
        *out = record;
    return true;
}

bool SampleLibrary::rename(qint64 id, const QString& name, QString* error)
{
    SampleRecord record = database_.sample(id);
    if (record.id < 0) {
        if (error)
            *error = QStringLiteral("That sample no longer exists.");
        return false;
    }
    record.name = name.trimmed().isEmpty() ? record.name : name.trimmed();
    if (!database_.updateSample(record, error))
        return false;
    emit changed();
    return true;
}

bool SampleLibrary::setCategory(qint64 id, const QString& category, QString* error)
{
    SampleRecord record = database_.sample(id);
    if (record.id < 0) {
        if (error)
            *error = QStringLiteral("That sample no longer exists.");
        return false;
    }
    record.category = category.trimmed().isEmpty() ? QStringLiteral("Uncategorised") : category.trimmed();
    if (!database_.updateSample(record, error))
        return false;
    emit changed();
    return true;
}

bool SampleLibrary::setFavorite(qint64 id, bool favorite, QString* error)
{
    SampleRecord record = database_.sample(id);
    if (record.id < 0) {
        if (error)
            *error = QStringLiteral("That sample no longer exists.");
        return false;
    }
    record.favorite = favorite;
    if (!database_.updateSample(record, error))
        return false;
    emit changed();
    return true;
}

bool SampleLibrary::remove(qint64 id, QString* error)
{
    const SampleRecord record = database_.sample(id);
    if (record.id < 0) {
        if (error)
            *error = QStringLiteral("That sample no longer exists.");
        return false;
    }
    if (!database_.deleteSample(id, error))
        return false;

    const QString folder = QDir(samplesDirectory_).absolutePath();
    if (QFileInfo(record.path).absolutePath() == folder)
        QFile::remove(record.path);
    emit changed();
    return true;
}

bool SampleLibrary::setBinding(const QString& hotkey, qint64 sampleId, QString* error)
{
    if (!database_.setBinding(hotkey, sampleId, error))
        return false;
    emit changed();
    return true;
}

bool SampleLibrary::clearBinding(const QString& hotkey, QString* error)
{
    if (!database_.clearBinding(hotkey, error))
        return false;
    emit changed();
    return true;
}

QHash<QString, qint64> SampleLibrary::bindings() const
{
    return database_.bindings();
}

bool SampleLibrary::loadAudio(const SampleRecord& record, PcmBuffer* buffer, QString* error) const
{
    if (!QFileInfo::exists(record.path)) {
        if (error)
            *error = QStringLiteral("The file for \"%1\" is missing.").arg(record.name);
        return false;
    }
    return readWav(record.path, buffer, error);
}

} // namespace djv
