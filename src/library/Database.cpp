#include "library/Database.h"

#include <QDir>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QVariant>

namespace djv {

namespace {

QString sortClause(SampleSort sort)
{
    switch (sort) {
    case SampleSort::NewestFirst:
        return QStringLiteral("created_at DESC, id DESC");
    case SampleSort::OldestFirst:
        return QStringLiteral("created_at ASC, id ASC");
    case SampleSort::NameAscending:
        return QStringLiteral("name COLLATE NOCASE ASC");
    case SampleSort::DurationDescending:
        return QStringLiteral("duration_ms DESC");
    }
    return QStringLiteral("created_at DESC");
}

SampleRecord readRecord(const QSqlQuery& query)
{
    SampleRecord record;
    record.id = query.value(0).toLongLong();
    record.name = query.value(1).toString();
    record.path = query.value(2).toString();
    record.category = query.value(3).toString();
    record.favorite = query.value(4).toInt() != 0;
    record.durationMs = query.value(5).toLongLong();
    record.sampleRate = query.value(6).toInt();
    record.channels = query.value(7).toInt();
    record.createdAt = QDateTime::fromString(query.value(8).toString(), Qt::ISODateWithMs);
    return record;
}

constexpr auto kSelectColumns =
    "SELECT id, name, path, category, favorite, duration_ms, sample_rate, channels, created_at "
    "FROM samples";

} // namespace

Database::Database()
    : connectionName_(QStringLiteral("djvoice-%1")
                          .arg(reinterpret_cast<quintptr>(this), 0, 16))
{
}

Database::~Database()
{
    close();
}

bool Database::open(const QString& filePath, QString* error)
{
    close();

    const QFileInfo info(filePath);
    if (!QDir().mkpath(info.absolutePath())) {
        if (error)
            *error = QStringLiteral("Cannot create the data folder %1").arg(info.absolutePath());
        return false;
    }

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName_);
    db.setDatabaseName(filePath);
    if (!db.open()) {
        if (error)
            *error = QStringLiteral("Cannot open the library database: %1")
                         .arg(db.lastError().text());
        QSqlDatabase::removeDatabase(connectionName_);
        return false;
    }

    QSqlQuery pragma(db);
    pragma.exec(QStringLiteral("PRAGMA journal_mode=WAL"));
    pragma.exec(QStringLiteral("PRAGMA foreign_keys=ON"));

    open_ = true;
    if (!createSchema(error)) {
        close();
        return false;
    }
    return true;
}

void Database::close()
{
    if (QSqlDatabase::contains(connectionName_)) {
        {
            QSqlDatabase db = QSqlDatabase::database(connectionName_, false);
            if (db.isOpen())
                db.close();
        }
        QSqlDatabase::removeDatabase(connectionName_);
    }
    open_ = false;
}

bool Database::isOpen() const
{
    return open_;
}

QString Database::defaultPath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(dir).filePath(QStringLiteral("library.sqlite"));
}

bool Database::createSchema(QString* error)
{
    QSqlDatabase db = QSqlDatabase::database(connectionName_, false);
    QSqlQuery query(db);
    const QStringList statements = {
        QStringLiteral("CREATE TABLE IF NOT EXISTS samples ("
                       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "name TEXT NOT NULL,"
                       "path TEXT NOT NULL UNIQUE,"
                       "category TEXT NOT NULL DEFAULT 'Uncategorised',"
                       "favorite INTEGER NOT NULL DEFAULT 0,"
                       "duration_ms INTEGER NOT NULL DEFAULT 0,"
                       "sample_rate INTEGER NOT NULL DEFAULT 0,"
                       "channels INTEGER NOT NULL DEFAULT 0,"
                       "created_at TEXT NOT NULL)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_samples_created "
                       "ON samples(created_at DESC)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS bindings ("
                       "hotkey TEXT PRIMARY KEY,"
                       "sample_id INTEGER NOT NULL REFERENCES samples(id) ON DELETE CASCADE)"),
    };
    for (const QString& statement : statements) {
        if (!query.exec(statement)) {
            if (error)
                *error = QStringLiteral("Cannot prepare the library database: %1")
                             .arg(query.lastError().text());
            return false;
        }
    }
    return true;
}

qint64 Database::insertSample(const SampleRecord& record, QString* error)
{
    QSqlQuery query(QSqlDatabase::database(connectionName_, false));
    query.prepare(QStringLiteral(
        "INSERT INTO samples (name, path, category, favorite, duration_ms, sample_rate, channels, "
        "created_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
    query.addBindValue(record.name);
    query.addBindValue(record.path);
    query.addBindValue(record.category.isEmpty() ? QStringLiteral("Uncategorised")
                                                 : record.category);
    query.addBindValue(record.favorite ? 1 : 0);
    query.addBindValue(static_cast<qulonglong>(record.durationMs));
    query.addBindValue(record.sampleRate);
    query.addBindValue(record.channels);
    query.addBindValue((record.createdAt.isValid() ? record.createdAt : QDateTime::currentDateTime())
                           .toString(Qt::ISODateWithMs));
    if (!query.exec()) {
        if (error)
            *error = QStringLiteral("Cannot add the sample to the library: %1")
                         .arg(query.lastError().text());
        return -1;
    }
    return query.lastInsertId().toLongLong();
}

bool Database::updateSample(const SampleRecord& record, QString* error)
{
    QSqlQuery query(QSqlDatabase::database(connectionName_, false));
    query.prepare(QStringLiteral("UPDATE samples SET name = ?, category = ?, favorite = ? WHERE id = ?"));
    query.addBindValue(record.name);
    query.addBindValue(record.category);
    query.addBindValue(record.favorite ? 1 : 0);
    query.addBindValue(record.id);
    if (!query.exec()) {
        if (error)
            *error = QStringLiteral("Cannot update the sample: %1").arg(query.lastError().text());
        return false;
    }
    return true;
}

bool Database::deleteSample(qint64 id, QString* error)
{
    QSqlQuery query(QSqlDatabase::database(connectionName_, false));
    query.prepare(QStringLiteral("DELETE FROM samples WHERE id = ?"));
    query.addBindValue(id);
    if (!query.exec()) {
        if (error)
            *error = QStringLiteral("Cannot delete the sample: %1").arg(query.lastError().text());
        return false;
    }
    return true;
}

QVector<SampleRecord> Database::samples(const QString& search, SampleSort sort) const
{
    QVector<SampleRecord> result;
    QSqlQuery query(QSqlDatabase::database(connectionName_, false));

    QString sql = QString::fromUtf8(kSelectColumns);
    if (!search.trimmed().isEmpty())
        sql += QStringLiteral(" WHERE name LIKE ? OR category LIKE ?");
    sql += QStringLiteral(" ORDER BY ") + sortClause(sort);

    query.prepare(sql);
    if (!search.trimmed().isEmpty()) {
        const QString like = QStringLiteral("%%%1%%").arg(search.trimmed());
        query.addBindValue(like);
        query.addBindValue(like);
    }
    if (!query.exec())
        return result;

    while (query.next())
        result.append(readRecord(query));
    return result;
}

SampleRecord Database::sample(qint64 id) const
{
    QSqlQuery query(QSqlDatabase::database(connectionName_, false));
    query.prepare(QString::fromUtf8(kSelectColumns) + QStringLiteral(" WHERE id = ?"));
    query.addBindValue(id);
    if (!query.exec() || !query.next())
        return {};
    return readRecord(query);
}

QStringList Database::categories() const
{
    QStringList result;
    QSqlQuery query(QSqlDatabase::database(connectionName_, false));
    if (!query.exec(QStringLiteral("SELECT DISTINCT category FROM samples ORDER BY category")))
        return result;
    while (query.next())
        result.append(query.value(0).toString());
    return result;
}

bool Database::setBinding(const QString& hotkey, qint64 sampleId, QString* error)
{
    QSqlQuery query(QSqlDatabase::database(connectionName_, false));
    query.prepare(QStringLiteral(
        "INSERT INTO bindings (hotkey, sample_id) VALUES (?, ?) "
        "ON CONFLICT(hotkey) DO UPDATE SET sample_id = excluded.sample_id"));
    query.addBindValue(hotkey);
    query.addBindValue(sampleId);
    if (!query.exec()) {
        if (error)
            *error = QStringLiteral("Cannot store the hotkey binding: %1")
                         .arg(query.lastError().text());
        return false;
    }
    return true;
}

bool Database::clearBinding(const QString& hotkey, QString* error)
{
    QSqlQuery query(QSqlDatabase::database(connectionName_, false));
    query.prepare(QStringLiteral("DELETE FROM bindings WHERE hotkey = ?"));
    query.addBindValue(hotkey);
    if (!query.exec()) {
        if (error)
            *error = QStringLiteral("Cannot remove the hotkey binding: %1")
                         .arg(query.lastError().text());
        return false;
    }
    return true;
}

QHash<QString, qint64> Database::bindings() const
{
    QHash<QString, qint64> result;
    QSqlQuery query(QSqlDatabase::database(connectionName_, false));
    if (!query.exec(QStringLiteral("SELECT hotkey, sample_id FROM bindings")))
        return result;
    while (query.next())
        result.insert(query.value(0).toString(), query.value(1).toLongLong());
    return result;
}

} // namespace djv
