#pragma once

#include <QString>

namespace djv {

enum class Language {
    English,
    Russian,
};

/// Interface language currently in use.
Language language();

void setLanguage(Language value);

Language languageFromCode(const QString& code);

QString languageCode(Language value);

/// Translates an interface string from the source language (English) into the
/// active one. Text that has no entry, or is already in the active language, is
/// returned unchanged, so the function is safe to call repeatedly.
QString T(const char* source);

QString T(const QString& source);

} // namespace djv
