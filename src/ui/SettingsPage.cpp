#include "ui/SettingsPage.h"

#include "app/AppController.h"
#include "i18n/Translator.h"
#include "ui/UiLanguage.h"

#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QCoreApplication>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QUrl>
#include <QVBoxLayout>

namespace djv {

namespace {

QFrame* makeCard(const QString& title, QVBoxLayout** body, QWidget* parent)
{
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("Card"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(20, 18, 20, 20);
    layout->setSpacing(10);
    auto* caption = new QLabel(title, card);
    caption->setObjectName(QStringLiteral("CardTitle"));
    layout->addWidget(caption);
    *body = layout;
    return card;
}

} // namespace

SettingsPage::SettingsPage(AppController* controller, QWidget* parent)
    : QWidget(parent)
    , controller_(controller)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(16);

    auto* title = new QLabel(QStringLiteral("Settings"), this);
    title->setObjectName(QStringLiteral("PageTitle"));
    auto* subtitle = new QLabel(QStringLiteral("Where your samples live and how playback behaves"), this);
    subtitle->setObjectName(QStringLiteral("PageSubtitle"));
    root->addWidget(title);
    root->addWidget(subtitle);

    QVBoxLayout* storageBody = nullptr;
    QFrame* storageCard = makeCard(QStringLiteral("STORAGE"), &storageBody, this);
    storageLabel_ = new QLabel(storageCard);
    storageLabel_->setObjectName(QStringLiteral("Muted"));
    storageLabel_->setWordWrap(true);
    storageLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    storageBody->addWidget(storageLabel_);

    auto* storageRow = new QHBoxLayout;
    auto* openSamples = new QPushButton(QStringLiteral("Open samples folder"), storageCard);
    auto* openData = new QPushButton(QStringLiteral("Open data folder"), storageCard);
    storageRow->addWidget(openSamples);
    storageRow->addWidget(openData);
    storageRow->addStretch();
    storageBody->addLayout(storageRow);
    root->addWidget(storageCard);

    QVBoxLayout* playbackBody = nullptr;
    QFrame* playbackCard = makeCard(QStringLiteral("PLAYBACK"), &playbackBody, this);
    auto* volumeRow = new QHBoxLayout;
    volumeRow->addWidget(new QLabel(QStringLiteral("Soundboard volume"), playbackCard));
    volumeSlider_ = new QSlider(Qt::Horizontal, playbackCard);
    volumeSlider_->setRange(0, 100);
    volumeSlider_->setValue(static_cast<int>(controller_->soundboard()->volume() * 100));
    volumeRow->addWidget(volumeSlider_, 1);
    playbackBody->addLayout(volumeRow);

    auto* languageRow = new QHBoxLayout;
    languageRow->addWidget(new QLabel(QStringLiteral("Language"), playbackCard));
    languageCombo_ = new QComboBox(playbackCard);
    languageCombo_->addItem(QStringLiteral("Русский"), QStringLiteral("ru"));
    languageCombo_->addItem(QStringLiteral("English"), QStringLiteral("en"));
    languageRow->addWidget(languageCombo_);
    languageRow->addStretch();
    playbackBody->addLayout(languageRow);
    root->addWidget(playbackCard);

    QVBoxLayout* hotkeyBody = nullptr;
    QFrame* hotkeyCard = makeCard(QStringLiteral("HOTKEYS AND AUDIO BACKEND"), &hotkeyBody, this);
    hotkeyStatus_ = new QLabel(hotkeyCard);
    hotkeyStatus_->setObjectName(QStringLiteral("Muted"));
    hotkeyStatus_->setWordWrap(true);
    hotkeyBody->addWidget(hotkeyStatus_);
    root->addWidget(hotkeyCard);

    QVBoxLayout* aboutBody = nullptr;
    QFrame* aboutCard = makeCard(QStringLiteral("ABOUT"), &aboutBody, this);
    aboutLabel_ = new QLabel(aboutCard);
    aboutLabel_->setObjectName(QStringLiteral("Muted"));
    aboutLabel_->setWordWrap(true);
    aboutBody->addWidget(aboutLabel_);
    root->addWidget(aboutCard);
    root->addStretch();

    connect(volumeSlider_, &QSlider::valueChanged, this, [this](int value) {
        controller_->soundboard()->setVolume(value / 100.0f);
    });
    connect(languageCombo_, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (index < 0)
            return;
        const QString code = languageCombo_->itemData(index).toString();
        QSettings settings;
        settings.setValue(QStringLiteral("ui/language"), code);
        setLanguage(languageFromCode(code));
        emit languageChanged();
    });
    connect(openSamples, &QPushButton::clicked, this, [this] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(controller_->library()->samplesDirectory()));
    });
    connect(openData, &QPushButton::clicked, this, [this] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(controller_->dataDirectory()));
    });
    connect(controller_, &AppController::hotkeyStateChanged, this, &SettingsPage::refresh);

    refresh();
    translateWidgets(this);
}

void SettingsPage::refresh()
{
    {
        QSignalBlocker languageBlocker(languageCombo_);
        const int index = languageCombo_->findData(languageCode(language()));
        if (index >= 0)
            languageCombo_->setCurrentIndex(index);
    }

    storageLabel_->setText(
        T(QStringLiteral("Samples: %1\nLibrary database: %2\nBuffered audio stays in memory only "
                         "until you save it."))
            .arg(QDir::toNativeSeparators(controller_->library()->samplesDirectory()),
                 QDir::toNativeSeparators(controller_->library()->databasePath())));

    const bool supported = controller_->hotkeys()->isSupported();
    hotkeyStatus_->setText(T(QStringLiteral("Audio backend: %1\nHotkeys: %2\nCapture hotkey: %3"))
                               .arg(controller_->backendName(),
                                    supported ? T(QStringLiteral("global, active in other apps"))
                                              : controller_->hotkeys()->backendName(),
                                    controller_->captureHotkey()));
    aboutLabel_->setText(
        T(QStringLiteral("DJ Voice %1 — always-on sample capture for streamers and DJs.\n"
                         "Built with C++20 and Qt 6. The MVP covers capture, library, editor, "
                         "soundboard and settings; effect racks and virtual microphone routing "
                         "come next."))
            .arg(QCoreApplication::applicationVersion()));
    translateWidgets(this);
}

} // namespace djv
