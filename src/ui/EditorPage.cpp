#include "ui/EditorPage.h"

#include "app/AppController.h"
#include "i18n/Translator.h"
#include "ui/UiLanguage.h"
#include "core/AudioProcessing.h"
#include "core/SampleNaming.h"
#include "ui/WaveformWidget.h"

#include <QDir>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QVBoxLayout>

#include <cmath>

namespace djv {

EditorPage::EditorPage(AppController* controller, QWidget* parent)
    : QWidget(parent)
    , controller_(controller)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(14);

    auto* header = new QHBoxLayout;
    auto* back = new QPushButton(QStringLiteral("← Back"), this);
    back->setObjectName(QStringLiteral("NavButton"));
    titleLabel_ = new QLabel(QStringLiteral("Editor"), this);
    titleLabel_->setObjectName(QStringLiteral("PageTitle"));
    header->addWidget(back);
    header->addSpacing(8);
    header->addWidget(titleLabel_);
    header->addStretch();
    saveButton_ = new QPushButton(QStringLiteral("Save copy"), this);
    saveButton_->setObjectName(QStringLiteral("Primary"));
    header->addWidget(saveButton_);
    root->addLayout(header);

    infoLabel_ = new QLabel(this);
    infoLabel_->setObjectName(QStringLiteral("Muted"));
    root->addWidget(infoLabel_);

    wave_ = new WaveformWidget(this);
    root->addWidget(wave_, 1);

    selectionLabel_ = new QLabel(this);
    selectionLabel_->setObjectName(QStringLiteral("Muted"));
    root->addWidget(selectionLabel_);

    auto* tools = new QHBoxLayout;
    tools->setSpacing(8);
    auto* play = new QPushButton(QStringLiteral("Play edited"), this);
    trimButton_ = new QPushButton(QStringLiteral("Trim to selection"), this);
    normalizeButton_ = new QPushButton(QStringLiteral("Normalise"), this);
    fadeInButton_ = new QPushButton(QStringLiteral("Fade in"), this);
    fadeOutButton_ = new QPushButton(QStringLiteral("Fade out"), this);
    auto* revert = new QPushButton(QStringLiteral("Revert"), this);
    tools->addWidget(play);
    tools->addWidget(trimButton_);
    tools->addWidget(normalizeButton_);
    tools->addWidget(fadeInButton_);
    tools->addWidget(fadeOutButton_);
    tools->addStretch();
    tools->addWidget(revert);
    root->addLayout(tools);

    statusLabel_ = new QLabel(this);
    statusLabel_->setObjectName(QStringLiteral("Muted"));
    statusLabel_->setWordWrap(true);
    root->addWidget(statusLabel_);

    connect(back, &QPushButton::clicked, this, &EditorPage::backRequested);
    connect(saveButton_, &QPushButton::clicked, this, &EditorPage::saveCopy);
    connect(play, &QPushButton::clicked, this, &EditorPage::playPreview);
    connect(wave_, &WaveformWidget::selectionChanged, this, &EditorPage::updateInfo);
    connect(trimButton_, &QPushButton::clicked, this, [this] {
        const int64_t start = wave_->selectionStart();
        const int64_t end = wave_->selectionEnd();
        if (end <= start || end - start >= buffer_.frames()) {
            statusLabel_->setText(QStringLiteral("Drag across the waveform to mark the part to keep."));
            return;
        }
        PcmBuffer trimmed = audio::slice(buffer_, start, end);
        audio::declick(trimmed);
        buffer_ = std::move(trimmed);
        wave_->setBuffer(buffer_);
        applyEdit(QStringLiteral("Trimmed to the selection."));
    });
    connect(normalizeButton_, &QPushButton::clicked, this, [this] {
        audio::normalize(buffer_, 0.98f);
        wave_->setBuffer(buffer_);
        applyEdit(QStringLiteral("Normalised to −0.2 dBFS."));
    });
    connect(fadeInButton_, &QPushButton::clicked, this, [this] {
        audio::fade(buffer_, buffer_.format.sampleRate / 2, true, false);
        wave_->setBuffer(buffer_);
        applyEdit(QStringLiteral("Added a 500 ms fade in."));
    });
    connect(fadeOutButton_, &QPushButton::clicked, this, [this] {
        audio::fade(buffer_, buffer_.format.sampleRate / 2, false, true);
        wave_->setBuffer(buffer_);
        applyEdit(QStringLiteral("Added a 500 ms fade out."));
    });
    connect(revert, &QPushButton::clicked, this, [this] {
        if (sampleId_ > 0) {
            openSample(sampleId_);
            statusLabel_->setText(QStringLiteral("Reloaded the file from disk, discarding edits."));
        }
    });

    updateInfo();
}

EditorPage::~EditorPage()
{
    cleanupPreview();
}

void EditorPage::openSample(qint64 sampleId)
{
    const SampleRecord record = controller_->library()->sample(sampleId);
    if (record.id < 0) {
        statusLabel_->setText(QStringLiteral("That sample is no longer in the library."));
        return;
    }
    QString error;
    PcmBuffer buffer;
    if (!controller_->library()->loadAudio(record, &buffer, &error)) {
        statusLabel_->setText(error);
        return;
    }
    sampleId_ = record.id;
    sampleName_ = record.name;
    buffer_ = std::move(buffer);
    titleLabel_->setText(record.name);
    wave_->setBuffer(buffer_);
    wave_->clearSelection();
    statusLabel_->setText(QStringLiteral("Drag on the waveform to mark a section, then trim it."));
    updateInfo();
}

void EditorPage::applyEdit(const QString& description)
{
    updateInfo();
    statusLabel_->setText(description + QStringLiteral(" Press \"Save copy\" to keep it."));
    cleanupPreview();
}

void EditorPage::playPreview()
{
    if (buffer_.empty())
        return;
    if (buffer_.durationMs() > 120000) {
        statusLabel_->setText(QStringLiteral("Preview is limited to clips under two minutes."));
        return;
    }

    cleanupPreview();
    const QDir tempDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation));
    previewPath_ = uniqueFilePath(tempDir, QStringLiteral("djvoice-preview"));
    QString error;
    if (!writeWav(previewPath_, buffer_, controller_->encoding(), &error)) {
        statusLabel_->setText(error);
        previewPath_.clear();
        return;
    }
    if (!controller_->soundboard()->playFile(-1, previewPath_, &error)) {
        statusLabel_->setText(error);
        cleanupPreview();
        return;
    }
    statusLabel_->setText(QStringLiteral("Playing the edited audio (unsaved)."));
}

void EditorPage::saveCopy()
{
    if (buffer_.empty()) {
        statusLabel_->setText(QStringLiteral("Nothing to save."));
        return;
    }
    QString error;
    const QString name = sampleName_.isEmpty()
                             ? QStringLiteral("Edited sample")
                             : sampleName_ + QStringLiteral(" (edited)");
    const auto saved = controller_->library()->saveCapture(buffer_, controller_->encoding(), name,
                                                           &error);
    if (!saved) {
        QMessageBox::warning(this, QStringLiteral("Save failed"), error);
        return;
    }
    statusLabel_->setText(QStringLiteral("Saved \"%1\" to the library.").arg(saved->name));
}

void EditorPage::updateInfo()
{
    if (buffer_.empty()) {
        infoLabel_->setText(T(QStringLiteral("No sample open.")));
        selectionLabel_->setText(QString());
        trimButton_->setEnabled(false);
        normalizeButton_->setEnabled(false);
        fadeInButton_->setEnabled(false);
        fadeOutButton_->setEnabled(false);
        saveButton_->setEnabled(false);
        return;
    }

    const float peak = audio::peak(buffer_);
    const float peakDb = peak > 0.0f ? 20.0f * std::log10(peak) : -120.0f;
    infoLabel_->setText(QStringLiteral("%1  ·  %2 kHz  ·  %3  ·  peak %4 dBFS")
                            .arg(QString::number(buffer_.durationMs() / 1000.0, 'f', 2) + QStringLiteral(" s"),
                                 QString::number(buffer_.format.sampleRate / 1000.0, 'f', 1),
                                 buffer_.format.channels == 1 ? QStringLiteral("mono")
                                                              : QStringLiteral("stereo"),
                                 QString::number(peakDb, 'f', 1)));

    const int64_t start = wave_->selectionStart();
    const int64_t end = wave_->selectionEnd();
    const int64_t frames = buffer_.frames();
    if (end > start) {
        selectionLabel_->setText(QStringLiteral("Selection: %1 s – %2 s (%3 s)")
                                     .arg(QString::number(static_cast<double>(start) / buffer_.format.sampleRate, 'f', 2),
                                          QString::number(static_cast<double>(end) / buffer_.format.sampleRate, 'f', 2),
                                          QString::number(static_cast<double>(end - start) / buffer_.format.sampleRate, 'f', 2)));
    } else {
        selectionLabel_->setText(QStringLiteral("Selection: none"));
    }

    trimButton_->setEnabled(end > start && end - start < frames);
    normalizeButton_->setEnabled(true);
    fadeInButton_->setEnabled(true);
    fadeOutButton_->setEnabled(true);
    saveButton_->setEnabled(true);
    translateWidgets(this);
}

void EditorPage::cleanupPreview()
{
    if (!previewPath_.isEmpty()) {
        QFile::remove(previewPath_);
        previewPath_.clear();
    }
}

} // namespace djv
