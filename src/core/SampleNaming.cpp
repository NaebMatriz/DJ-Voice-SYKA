#include "core/SampleNaming.h"

#include <QFileInfo>

namespace djv {

QString formatSampleName(const QDateTime& when, const QString& pattern)
{
    return when.toString(pattern.isEmpty() ? QStringLiteral("yyyy-MM-dd_HH-mm-ss") : pattern);
}

QString buildSampleFileName(const QDateTime& when, const QString& pattern, const QString& extension)
{
    const QString ext = extension.startsWith('.') ? extension.mid(1) : extension;
    return formatSampleName(when, pattern) + QLatin1Char('.') + ext;
}

QString uniqueFilePath(const QDir& dir, const QString& baseName, const QString& extension)
{
    const QString ext = extension.startsWith('.') ? extension.mid(1) : extension;
    const QString suffix = ext.isEmpty() ? QString() : QLatin1Char('.') + ext;
    const QString base = baseName.isEmpty() ? QStringLiteral("sample") : baseName;

    QString candidate = dir.filePath(base + suffix);
    int counter = 2;
    while (QFileInfo::exists(candidate)) {
        candidate = dir.filePath(QStringLiteral("%1-%2%3").arg(base).arg(counter).arg(suffix));
        ++counter;
    }
    return candidate;
}

} // namespace djv
