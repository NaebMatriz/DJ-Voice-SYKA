#pragma once

#include <QString>

class QApplication;

namespace djv::theme {

/// Installs the dark studio palette and the widget stylesheet.
void apply(QApplication& app);

QString accentColor();
QString dangerColor();
QString successColor();
QString mutedColor();

/// Stylesheet fragment for a "card" QFrame.
QString cardStyle();

} // namespace djv::theme
