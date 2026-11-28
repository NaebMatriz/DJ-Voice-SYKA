#pragma once

#include <QDateTime>
#include <QDir>
#include <QString>

namespace djv {

/// Renders the default capture name, e.g. "2024-05-01_21-15-08".
QString formatSampleName(const QDateTime& when,
                         const QString& pattern = QStringLiteral("yyyy-MM-dd_HH-mm-ss"));

QString buildSampleFileName(const QDateTime& when,
                            const QString& pattern = QStringLiteral("yyyy-MM-dd_HH-mm-ss"),
                            const QString& extension = QStringLiteral("wav"));

/// Returns `dir/baseName.ext`, adding "-2", "-3", ... when the name is taken.
QString uniqueFilePath(const QDir& dir, const QString& baseName,
                       const QString& extension = QStringLiteral("wav"));

} // namespace djv
