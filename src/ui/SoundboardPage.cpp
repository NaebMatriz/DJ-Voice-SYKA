#include "ui/SoundboardPage.h"

#include "app/AppController.h"
#include "i18n/Translator.h"
#include "ui/UiLanguage.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

namespace djv {

namespace {

QStringList defaultPadKeys()
{
    QStringList keys;
    for (int i = 1; i <= 9; ++i)
        keys.append(QStringLiteral("F%1").arg(i));
    return keys;
}

} // namespace

SoundboardPage::SoundboardPage(AppController* controller, QWidget* parent)
    : QWidget(parent)
    , controller_(controller)
{
    padKeys_ = QSettings().value(QStringLiteral("soundboard/padKeys"), defaultPadKeys())
                   .toStringList();
    if (padKeys_.size() != 9)
        padKeys_ = defaultPadKeys();

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(16);

    auto* header = new QHBoxLayout;
    auto* titles = new QVBoxLayout;
    auto* title = new QLabel(QStringLiteral("Soundboard"), this);
    title->setObjectName(QStringLiteral("PageTitle"));
    auto* subtitle = new QLabel(QStringLiteral("Pads play instantly, alone or on top of each other"),
                                this);
    subtitle->setObjectName(QStringLiteral("PageSubtitle"));
    titles->addWidget(title);
    titles->addWidget(subtitle);
    header->addLayout(titles);
    header->addStretch();
    auto* stopAll = new QPushButton(QStringLiteral("Stop all"), this);
    header->addWidget(stopAll);
    root->addLayout(header);

    auto* grid = new QGridLayout;
    grid->setSpacing(12);
    for (int i = 0; i < 9; ++i) {
        auto* pad = new QPushButton(this);
        pad->setMinimumHeight(96);
        pad->setContextMenuPolicy(Qt::CustomContextMenu);
        pads_[static_cast<size_t>(i)] = pad;
        grid->addWidget(pad, i / 3, i % 3);

        connect(pad, &QPushButton::clicked, this, [this, i] {
            const qint64 id = controller_->library()->bindings().value(padKey(i), -1);
            if (id > 0)
                controller_->playSample(id);
        });
        connect(pad, &QPushButton::customContextMenuRequested, this,
                [this, i, pad](const QPoint& pos) {
                    QMenu menu(this);
                    QAction* assign = menu.addAction(QStringLiteral("Assign sample…"));
                    QAction* hotkey = menu.addAction(QStringLiteral("Change hotkey…"));
                    QAction* clear = menu.addAction(QStringLiteral("Clear pad"));
                    QAction* chosen = menu.exec(pad->mapToGlobal(pos));
                    if (chosen == assign)
                        assignSample(i);
                    else if (chosen == hotkey)
                        changeHotkey(i);
                    else if (chosen == clear)
                        clearPad(i);
                });
    }
    root->addLayout(grid, 1);

    hint_ = new QLabel(this);
    hint_->setObjectName(QStringLiteral("Muted"));
    hint_->setWordWrap(true);
    root->addWidget(hint_);

    connect(stopAll, &QPushButton::clicked, this,
            [this] { controller_->soundboard()->stopAll(); });
    connect(controller_, &AppController::libraryChanged, this, &SoundboardPage::refresh);
    connect(controller_, &AppController::hotkeyStateChanged, this,
            [this](bool active, const QString& message) {
                hint_->setText(active
                                   ? QStringLiteral("Pads respond to their hotkeys from any application.")
                                   : QStringLiteral("Global hotkeys are unavailable (%1); pads work "
                                                    "while this window is focused.")
                                         .arg(message));
            });
    refresh();
}

QString SoundboardPage::padKey(int pad) const
{
    return padKeys_.value(pad, defaultPadKeys().value(pad));
}

void SoundboardPage::refresh()
{
    const auto bindings = controller_->library()->bindings();
    for (int i = 0; i < 9; ++i) {
        const QString key = padKey(i);
        const qint64 id = bindings.value(key, -1);
        QString label = key + QStringLiteral("   ·   ") + T(QStringLiteral("empty pad"));
        if (id > 0) {
            const SampleRecord record = controller_->library()->sample(id);
            label = key + QStringLiteral("   ·   ")
                + (record.id > 0 ? record.name : T(QStringLiteral("missing sample")));
        }
        auto* pad = pads_[static_cast<size_t>(i)];
        pad->setText(label);
        pad->setStyleSheet(id > 0
                               ? QStringLiteral("QPushButton { text-align: left; padding: 12px;"
                                                " font-size: 14px; background: #1B2431;"
                                                " border: 1px solid #2C3A4D; }")
                               : QStringLiteral("QPushButton { text-align: left; padding: 12px;"
                                                " font-size: 14px; color: #7C8A9E; }"));
    }
    translateWidgets(this);
}

void SoundboardPage::assignSample(int pad)
{
    const auto samples = controller_->library()->samples();
    if (samples.isEmpty()) {
        hint_->setText(QStringLiteral("The library is empty — capture something first."));
        return;
    }
    QStringList names;
    QHash<QString, qint64> ids;
    for (const SampleRecord& record : samples) {
        QString label = record.name;
        while (ids.contains(label))
            label += QStringLiteral("*");
        names.append(label);
        ids.insert(label, record.id);
    }
    bool ok = false;
    const QString chosen = QInputDialog::getItem(this, QStringLiteral("Assign sample"),
                                                 QStringLiteral("Pad plays:"), names, 0, false, &ok);
    if (!ok || chosen.isEmpty())
        return;
    QString error;
    if (!controller_->library()->setBinding(padKey(pad), ids.value(chosen), &error))
        hint_->setText(error);
    refresh();
}

void SoundboardPage::changeHotkey(int pad)
{
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Pad hotkey"));
    auto* layout = new QVBoxLayout(&dialog);
    layout->addWidget(new QLabel(QStringLiteral("Press the key combination for this pad:"), &dialog));
    auto* edit = new QKeySequenceEdit(&dialog);
    edit->setKeySequence(QKeySequence(padKey(pad)));
    layout->addWidget(edit);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const QString newKey = edit->keySequence().toString(QKeySequence::PortableText);
    if (newKey.isEmpty() || newKey == padKey(pad))
        return;

    const qint64 id = controller_->library()->bindings().value(padKey(pad), -1);
    QString error;
    if (id > 0) {
        controller_->library()->clearBinding(padKey(pad), &error);
        if (!controller_->library()->setBinding(newKey, id, &error)) {
            hint_->setText(error);
            return;
        }
    } else {
        // Rebinding the key also removes a stale binding stored under it.
        controller_->library()->clearBinding(newKey, &error);
    }

    padKeys_[pad] = newKey;
    QSettings().setValue(QStringLiteral("soundboard/padKeys"), padKeys_);
    refresh();
}

void SoundboardPage::clearPad(int pad)
{
    QString error;
    if (!controller_->library()->clearBinding(padKey(pad), &error))
        hint_->setText(error);
    refresh();
}

} // namespace djv
