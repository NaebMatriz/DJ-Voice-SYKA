#include "ui/LibraryPage.h"

#include "app/AppController.h"
#include "i18n/Translator.h"
#include "ui/UiLanguage.h"

#include <QComboBox>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace djv {

namespace {

QString durationText(int64_t ms)
{
    const double seconds = ms / 1000.0;
    if (seconds < 60.0)
        return QStringLiteral("%1 s").arg(seconds, 0, 'f', seconds < 10.0 ? 1 : 0);
    return QStringLiteral("%1:%2").arg(static_cast<int>(seconds) / 60)
        .arg(static_cast<int>(seconds) % 60, 2, 10, QLatin1Char('0'));
}

} // namespace

LibraryPage::LibraryPage(AppController* controller, QWidget* parent)
    : QWidget(parent)
    , controller_(controller)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(16);

    auto* title = new QLabel(QStringLiteral("Library"), this);
    title->setObjectName(QStringLiteral("PageTitle"));
    auto* subtitle = new QLabel(QStringLiteral("Every clip you kept, ready to play or edit"), this);
    subtitle->setObjectName(QStringLiteral("PageSubtitle"));
    root->addWidget(title);
    root->addWidget(subtitle);

    auto* filterRow = new QHBoxLayout;
    search_ = new QLineEdit(this);
    search_->setPlaceholderText(QStringLiteral("Search by name or category…"));
    search_->setClearButtonEnabled(true);
    sort_ = new QComboBox(this);
    sort_->addItem(QStringLiteral("Newest first"), static_cast<int>(SampleSort::NewestFirst));
    sort_->addItem(QStringLiteral("Oldest first"), static_cast<int>(SampleSort::OldestFirst));
    sort_->addItem(QStringLiteral("Name A–Z"), static_cast<int>(SampleSort::NameAscending));
    sort_->addItem(QStringLiteral("Longest first"), static_cast<int>(SampleSort::DurationDescending));
    filterRow->addWidget(search_, 1);
    filterRow->addWidget(sort_);
    root->addLayout(filterRow);

    list_ = new QListWidget(this);
    list_->setAlternatingRowColors(false);
    root->addWidget(list_, 1);

    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    playButton_ = new QPushButton(QStringLiteral("Play"), this);
    playButton_->setObjectName(QStringLiteral("Primary"));
    stopButton_ = new QPushButton(QStringLiteral("Stop all"), this);
    editButton_ = new QPushButton(QStringLiteral("Edit"), this);
    renameButton_ = new QPushButton(QStringLiteral("Rename"), this);
    favoriteButton_ = new QPushButton(QStringLiteral("Favourite"), this);
    deleteButton_ = new QPushButton(QStringLiteral("Delete"), this);
    deleteButton_->setObjectName(QStringLiteral("Danger"));
    auto* importButton = new QPushButton(QStringLiteral("Import WAV…"), this);

    buttons->addWidget(playButton_);
    buttons->addWidget(stopButton_);
    buttons->addWidget(editButton_);
    buttons->addWidget(renameButton_);
    buttons->addWidget(favoriteButton_);
    buttons->addStretch();
    buttons->addWidget(importButton);
    buttons->addWidget(deleteButton_);
    root->addLayout(buttons);

    connect(search_, &QLineEdit::textChanged, this, &LibraryPage::refresh);
    connect(sort_, &QComboBox::currentIndexChanged, this, &LibraryPage::refresh);
    connect(list_, &QListWidget::itemSelectionChanged, this, &LibraryPage::updateButtons);
    connect(list_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem*) {
        const qint64 id = selectedSampleId();
        if (id > 0)
            controller_->playSample(id);
    });

    connect(playButton_, &QPushButton::clicked, this, [this] {
        const qint64 id = selectedSampleId();
        if (id > 0)
            controller_->playSample(id);
    });
    connect(stopButton_, &QPushButton::clicked, this,
            [this] { controller_->soundboard()->stopAll(); });
    connect(editButton_, &QPushButton::clicked, this, [this] {
        const qint64 id = selectedSampleId();
        if (id > 0)
            emit editRequested(id);
    });
    connect(renameButton_, &QPushButton::clicked, this, [this] {
        const qint64 id = selectedSampleId();
        if (id <= 0)
            return;
        const SampleRecord record = controller_->library()->sample(id);
        bool ok = false;
        const QString name = QInputDialog::getText(this, QStringLiteral("Rename sample"),
                                                   QStringLiteral("New name:"), QLineEdit::Normal,
                                                   record.name, &ok);
        if (!ok || name.trimmed().isEmpty())
            return;
        QString error;
        if (!controller_->library()->rename(id, name, &error))
            QMessageBox::warning(this, QStringLiteral("Rename failed"), error);
    });
    connect(favoriteButton_, &QPushButton::clicked, this, [this] {
        const qint64 id = selectedSampleId();
        if (id <= 0)
            return;
        const SampleRecord record = controller_->library()->sample(id);
        QString error;
        if (!controller_->library()->setFavorite(id, !record.favorite, &error))
            QMessageBox::warning(this, QStringLiteral("Could not update"), error);
    });
    connect(deleteButton_, &QPushButton::clicked, this, [this] {
        const qint64 id = selectedSampleId();
        if (id <= 0)
            return;
        const SampleRecord record = controller_->library()->sample(id);
        const auto answer = QMessageBox::question(
            this, QStringLiteral("Delete sample"),
            QStringLiteral("Delete \"%1\" and its audio file?").arg(record.name));
        if (answer != QMessageBox::Yes)
            return;
        QString error;
        if (!controller_->library()->remove(id, &error))
            QMessageBox::warning(this, QStringLiteral("Delete failed"), error);
    });
    connect(importButton, &QPushButton::clicked, this, [this] {
        const QStringList files = QFileDialog::getOpenFileNames(
            this, QStringLiteral("Import audio"), QString(),
            QStringLiteral("WAV audio (*.wav);;All files (*)"));
        QStringList failures;
        for (const QString& file : files) {
            QString error;
            if (!controller_->library()->importFile(file, &error))
                failures.append(QStringLiteral("%1: %2").arg(file, error));
        }
        if (!failures.isEmpty())
            QMessageBox::warning(this, QStringLiteral("Some files were skipped"),
                                 failures.join(QLatin1Char('\n')));
    });

    connect(controller_, &AppController::libraryChanged, this, &LibraryPage::refresh);
    connect(controller_->soundboard(), &Soundboard::voicesChanged, this,
            &LibraryPage::updateButtons);

    refresh();
}

qint64 LibraryPage::selectedSampleId() const
{
    const auto items = list_->selectedItems();
    if (items.isEmpty())
        return -1;
    return items.first()->data(Qt::UserRole).toLongLong();
}

void LibraryPage::refresh()
{
    const qint64 keep = selectedSampleId();
    list_->clear();

    const auto sort = static_cast<SampleSort>(sort_->currentData().toInt());
    const auto samples = controller_->library()->samples(search_->text(), sort);
    for (const SampleRecord& record : samples) {
        const QString text = QStringLiteral("%1%2    ·    %3    ·    %4    ·    %5")
                                 .arg(record.favorite ? QStringLiteral("★ ") : QString(),
                                      record.name, durationText(record.durationMs),
                                      record.category,
                                      record.createdAt.toString(QStringLiteral("d MMM yyyy HH:mm")));
        auto* item = new QListWidgetItem(text, list_);
        item->setData(Qt::UserRole, record.id);
        if (record.id == keep)
            item->setSelected(true);
    }

    if (samples.isEmpty())
        list_->addItem(search_->text().isEmpty()
                           ? T(QStringLiteral("The library is empty. Capture something with the hotkey."))
                           : T(QStringLiteral("No samples match that search.")));

    updateButtons();
    translateWidgets(this);
}

void LibraryPage::updateButtons()
{
    const qint64 id = selectedSampleId();
    const bool hasSelection = id > 0;
    const SampleRecord record = hasSelection ? controller_->library()->sample(id) : SampleRecord{};
    playButton_->setEnabled(hasSelection);
    editButton_->setEnabled(hasSelection);
    renameButton_->setEnabled(hasSelection);
    deleteButton_->setEnabled(hasSelection);
    favoriteButton_->setEnabled(hasSelection);
    favoriteButton_->setText(hasSelection && record.favorite ? T(QStringLiteral("Unfavourite"))
                                                            : T(QStringLiteral("Favourite")));
    stopButton_->setEnabled(controller_->soundboard()->activeVoices() > 0);
}

} // namespace djv
