#pragma once

#include <QDateTime>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

#include <cstdint>

namespace djv {

struct SampleRecord {
    qint64 id = -1;
    QString name;
    QString path;
    QString category;
    bool favorite = false;
    int64_t durationMs = 0;
    int sampleRate = 0;
    int channels = 0;
    QDateTime createdAt;
};

enum class SampleSort {
    NewestFirst,
    OldestFirst,
    NameAscending,
    DurationDescending,
};

/// SQLite-backed sample metadata store. It must be used from a single
/// (GUI) thread.
class Database
{
public:
    Database();
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    bool open(const QString& filePath, QString* error = nullptr);
    void close();
    bool isOpen() const;

    static QString defaultPath();

    qint64 insertSample(const SampleRecord& record, QString* error = nullptr);
    bool updateSample(const SampleRecord& record, QString* error = nullptr);
    bool deleteSample(qint64 id, QString* error = nullptr);

    QVector<SampleRecord> samples(const QString& search = QString(),
                                  SampleSort sort = SampleSort::NewestFirst) const;
    SampleRecord sample(qint64 id) const;
    QStringList categories() const;

    bool setBinding(const QString& hotkey, qint64 sampleId, QString* error = nullptr);
    bool clearBinding(const QString& hotkey, QString* error = nullptr);
    QHash<QString, qint64> bindings() const;

private:
    bool createSchema(QString* error);
    QString connectionName_;
    bool open_ = false;
};

} // namespace djv
