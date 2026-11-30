#include "ui/UiLanguage.h"

#include "i18n/Translator.h"

#include <QAbstractButton>
#include <QComboBox>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QTabWidget>
#include <QTableWidget>
#include <QWidget>

namespace djv {

namespace {

void translateWidget(QWidget* widget)
{
    if (auto* label = qobject_cast<QLabel*>(widget)) {
        label->setText(T(label->text()));
        return;
    }
    if (auto* group = qobject_cast<QGroupBox*>(widget)) {
        group->setTitle(T(group->title()));
        return;
    }
    if (auto* button = qobject_cast<QAbstractButton*>(widget)) {
        const QString translated = T(button->text());
        if (translated != button->text())
            button->setText(translated);
        return;
    }
    if (auto* line = qobject_cast<QLineEdit*>(widget)) {
        const QString translated = T(line->placeholderText());
        if (translated != line->placeholderText())
            line->setPlaceholderText(translated);
        return;
    }
    if (auto* combo = qobject_cast<QComboBox*>(widget)) {
        for (int index = 0; index < combo->count(); ++index) {
            const QString text = combo->itemText(index);
            const QString translated = T(text);
            if (translated != text)
                combo->setItemText(index, translated);
        }
        return;
    }
    if (auto* tabs = qobject_cast<QTabWidget*>(widget)) {
        for (int index = 0; index < tabs->count(); ++index) {
            const QString text = tabs->tabText(index);
            const QString translated = T(text);
            if (translated != text)
                tabs->setTabText(index, translated);
        }
        return;
    }
    if (auto* table = qobject_cast<QTableWidget*>(widget)) {
        for (int column = 0; column < table->columnCount(); ++column) {
            if (QTableWidgetItem* item = table->horizontalHeaderItem(column)) {
                const QString text = item->text();
                const QString translated = T(text);
                if (translated != text)
                    item->setText(translated);
            }
        }
        return;
    }
    if (auto* list = qobject_cast<QListWidget*>(widget)) {
        for (int row = 0; row < list->count(); ++row) {
            if (QListWidgetItem* item = list->item(row)) {
                const QString text = item->text();
                const QString translated = T(text);
                if (translated != text)
                    item->setText(translated);
            }
        }
        return;
    }
    if (auto* menu = qobject_cast<QMenu*>(widget)) {
        for (QAction* action : menu->actions()) {
            const QString text = action->text();
            const QString translated = T(text);
            if (translated != text)
                action->setText(translated);
        }
    }
}

} // namespace

void translateWidgets(QWidget* root)
{
    if (root == nullptr)
        return;
    translateWidget(root);
    const QList<QWidget*> children = root->findChildren<QWidget*>(QString(), Qt::FindChildrenRecursively);
    for (QWidget* child : children)
        translateWidget(child);
}

} // namespace djv
