#include "ui/DashboardPage.h"

#include "app/AppController.h"
#include "i18n/Translator.h"
#include "ui/UiLanguage.h"
#include "ui/LevelMeter.h"

#include <QDateTime>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>

namespace djv {

namespace {

QString durationText(int64_t ms)
{
    const double seconds = ms / 1000.0;
    return QStringLiteral("%1 s").arg(seconds, 0, 'f', seconds < 10.0 ? 1 : 0);
}

QFrame* makeCard(const QString& title, QVBoxLayout** body, QWidget* parent)
{
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("Card"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(18, 16, 18, 18);
    layout->setSpacing(12);

    auto* caption = new QLabel(title, card);
    caption->setObjectName(QStringLiteral("CardTitle"));
    caption->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    layout->addWidget(caption);

    *body = layout;
    return card;
}

} // namespace

DashboardPage::DashboardPage(AppController* controller, QWidget* parent)
    : QWidget(parent)
    , controller_(controller)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(18);

    auto* titleRow = new QHBoxLayout;
    auto* titles = new QVBoxLayout;
    auto* title = new QLabel(QStringLiteral("Dashboard"), this);
    title->setObjectName(QStringLiteral("PageTitle"));
    auto* subtitle = new QLabel(QStringLiteral("Always-on rolling capture of what you hear"), this);
    subtitle->setObjectName(QStringLiteral("PageSubtitle"));
    titles->addWidget(title);
    titles->addWidget(subtitle);
    titleRow->addLayout(titles);
    titleRow->addStretch();

    stateChip_ = new QLabel(this);
    stateChip_->setObjectName(QStringLiteral("Chip"));
    titleRow->addWidget(stateChip_);
    root->addLayout(titleRow);

    QVBoxLayout* captureBody = nullptr;
    QFrame* captureCard = makeCard(QStringLiteral("CAPTURE"), &captureBody, this);

    meter_ = new LevelMeter(captureCard);
    captureBody->addWidget(meter_);

    auto* captureRow = new QHBoxLayout;
    captureRow->setSpacing(12);
    captureButton_ = new QPushButton(QStringLiteral("Save the last 5 s"), captureCard);
    captureButton_->setObjectName(QStringLiteral("Primary"));
    captureButton_->setMinimumHeight(42);
    captureRow->addWidget(captureButton_, 2);

    hotkeyLabel_ = new QLabel(captureCard);
    hotkeyLabel_->setObjectName(QStringLiteral("Muted"));
    captureRow->addWidget(hotkeyLabel_, 1);
    captureBody->addLayout(captureRow);
    root->addWidget(captureCard);

    QVBoxLayout* bufferBody = nullptr;
    QFrame* bufferCard = makeCard(QStringLiteral("BUFFER LENGTH"), &bufferBody, this);
    auto* bufferRow = new QHBoxLayout;
    bufferSlider_ = new QSlider(Qt::Horizontal, bufferCard);
    bufferSlider_->setRange(3, 30);
    bufferSlider_->setSingleStep(1);
    bufferSlider_->setPageStep(1);
    bufferValue_ = new QLabel(bufferCard);
    bufferValue_->setObjectName(QStringLiteral("Muted"));
    bufferValue_->setMinimumWidth(90);
    bufferValue_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    bufferRow->addWidget(bufferSlider_, 1);
    bufferRow->addWidget(bufferValue_);
    bufferBody->addLayout(bufferRow);
    root->addWidget(bufferCard);

    QVBoxLayout* recentBody = nullptr;
    QFrame* recentCard = makeCard(QStringLiteral("RECENT SAMPLES"), &recentBody, this);
    recent_ = new QListWidget(recentCard);
    recent_->setMinimumHeight(150);
    recentBody->addWidget(recent_, 1);

    recentEmpty_ = new QLabel(QStringLiteral("Nothing saved yet. Hit the hotkey whenever something good happens."),
                              recentCard);
    recentEmpty_->setObjectName(QStringLiteral("Muted"));
    recentEmpty_->setWordWrap(true);
    recentEmpty_->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    recentBody->addWidget(recentEmpty_);
    recentBody->addStretch();

    auto* recentRow = new QHBoxLayout;
    auto* openLibrary = new QPushButton(QStringLiteral("Open library"), recentCard);
    recentRow->addStretch();
    recentRow->addWidget(openLibrary);
    recentBody->addLayout(recentRow);
    root->addWidget(recentCard, 1);

    connect(captureButton_, &QPushButton::clicked, controller_, &AppController::captureNow);
    connect(openLibrary, &QPushButton::clicked, this, &DashboardPage::openLibraryRequested);
    connect(recent_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        if (item != nullptr)
            emit openLibraryRequested();
    });
    connect(bufferSlider_, &QSlider::valueChanged, this, [this](int value) {
        controller_->setBufferSeconds(value);
        updateBufferLabel();
    });
    connect(controller_, &AppController::captureStateChanged, this,
            &DashboardPage::updateCaptureState);
    connect(controller_, &AppController::levelChanged, this, [this](float level) {
        meter_->setLevel(level);
    });
    connect(controller_, &AppController::libraryChanged, this, &DashboardPage::refresh);

    updateCaptureState(controller_->isCapturing());
    bufferSlider_->setValue(static_cast<int>(controller_->bufferSeconds()));
    updateBufferLabel();
    refresh();
}

void DashboardPage::updateBufferLabel()
{
    const double seconds = controller_->bufferSeconds();
    bufferValue_->setText(T(QStringLiteral("%1 s  •  %2 MB"))
                              .arg(QString::number(seconds, 'f', 0),
                                   QString::number(seconds * 48000 * 2 * 2 / (1024.0 * 1024.0), 'f', 1)));
    captureButton_->setText(T(QStringLiteral("Save the last %1 s")).arg(seconds, 0, 'f', 0));
    hotkeyLabel_->setText(T(QStringLiteral("Hotkey: %1")).arg(controller_->captureHotkey()));
}

void DashboardPage::updateCaptureState(bool capturing)
{
    stateChip_->setText(capturing ? T(QStringLiteral("●  CAPTURING"))
                                  : T(QStringLiteral("●  CAPTURE OFF")));
    stateChip_->setStyleSheet(
        capturing ? QStringLiteral("color: #3ED598; border-color: #1F4A3A;")
                  : QStringLiteral("color: #FF5C7A; border-color: #4A2630;"));
    captureButton_->setEnabled(capturing);
    meter_->setActive(capturing);
    hotkeyLabel_->setText(T(QStringLiteral("Hotkey: %1")).arg(controller_->captureHotkey()));
    updateBufferLabel();
}

void DashboardPage::refresh()
{
    const auto samples = controller_->library()->samples();
    recent_->clear();
    int shown = 0;
    for (const SampleRecord& record : samples) {
        if (shown >= 8)
            break;
        const QString text = QStringLiteral("%1    ·    %2    ·    %3")
                                 .arg(record.name, durationText(record.durationMs),
                                      record.createdAt.toString(QStringLiteral("HH:mm")));
        auto* item = new QListWidgetItem(text, recent_);
        item->setData(Qt::UserRole, record.id);
        ++shown;
    }
    recentEmpty_->setVisible(shown == 0);
    recent_->setVisible(shown > 0);

    if (bufferSlider_->value() != static_cast<int>(controller_->bufferSeconds())) {
        QSignalBlocker blocker(bufferSlider_);
        bufferSlider_->setValue(static_cast<int>(controller_->bufferSeconds()));
    }
    updateBufferLabel();
    translateWidgets(this);
}

} // namespace djv
