#pragma once

class QWidget;

namespace djv {

/// Translates every text a finished widget tree shows: labels, buttons, group
/// titles, placeholders, combo entries, list and table headers. Calling it
/// again after changing the language switches the whole window over, so UI code
/// can keep writing plain source text.
void translateWidgets(QWidget* root);

} // namespace djv
