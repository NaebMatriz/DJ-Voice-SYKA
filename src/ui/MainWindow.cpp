#include "ui/MainWindow.h"

#include "app/AppController.h"
#include "i18n/Translator.h"
#include "ui/CapturePage.h"
#include "ui/DashboardPage.h"
#include "ui/EditorPage.h"
#include "ui/LibraryPage.h"
#include "ui/SettingsPage.h"
#include "ui/SoundboardPage.h"
#include "ui/UiLanguage.h"

#include <QButtonGroup>
#include <QCoreApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QStatusBar>
#include <QVBoxLayout>

namespace djv {

namespace {
constexpr int kEditorPage = 3;
}

MainWindow::MainWindow(AppController* controller, QWidget* parent)
    : QMainWindow(parent)
    , controller_(controller)
{
    setWindowTitle(QStringLiteral("DJ Voice"));
    setMinimumSize(1040, 700);
    resize(1180, 760);

    auto* root = new QWidget(this);
    root->setObjectName(QStringLiteral("Root"));
    auto* rootLayout = new QHBoxLayout(root);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    auto* sidebar = new QFrame(root);
    sidebar->setObjectName(QStringLiteral("Sidebar"));
    sidebar->setFixedWidth(228);
    auto* sidebarLayout = new QVBoxLayout(sidebar);
    sidebarLayout->setContentsMargins(16, 22, 16, 18);
    sidebarLayout->setSpacing(6);

    auto* logoRow = new QHBoxLayout;
    auto* logo = new QLabel(QStringLiteral("DJ"), sidebar);
    logo->setObjectName(QStringLiteral("Logo"));
    auto* logoAccent = new QLabel(QStringLiteral("Voice"), sidebar);
    logoAccent->setObjectName(QStringLiteral("LogoAccent"));
    logoRow->addWidget(logo);
    logoRow->addWidget(logoAccent);
    logoRow->addStretch();
    sidebarLayout->addLayout(logoRow);
    sidebarLayout->addSpacing(18);

    navLayout_ = new QVBoxLayout;
    navLayout_->setSpacing(4);
    sidebarLayout->addLayout(navLayout_);

    stack_ = new QStackedWidget(root);
    dashboard_ = new DashboardPage(controller, stack_);
    capturePage_ = new CapturePage(controller, stack_);
    libraryPage_ = new LibraryPage(controller, stack_);
    editorPage_ = new EditorPage(controller, stack_);
    soundboardPage_ = new SoundboardPage(controller, stack_);
    settingsPage_ = new SettingsPage(controller, stack_);

    stack_->addWidget(dashboard_);   // 0
    stack_->addWidget(capturePage_); // 1
    stack_->addWidget(libraryPage_); // 2
    stack_->addWidget(editorPage_);  // 3
    stack_->addWidget(soundboardPage_); // 4
    stack_->addWidget(settingsPage_);   // 5

    navGroup_ = new QButtonGroup(this);
    navGroup_->setExclusive(true);

    addNavButton(QStringLiteral("Dashboard"), 0);
    addNavButton(QStringLiteral("Capture"), 1);
    addNavButton(QStringLiteral("Library"), 2);
    addNavButton(QStringLiteral("Soundboard"), 4);
    addNavButton(QStringLiteral("Settings"), 5);

    sidebarLayout->addStretch();
    auto* version = new QLabel(QStringLiteral("v%1").arg(QCoreApplication::applicationVersion()),
                               sidebar);
    version->setObjectName(QStringLiteral("Muted"));
    sidebarLayout->addWidget(version);

    rootLayout->addWidget(sidebar);
    rootLayout->addWidget(stack_, 1);
    setCentralWidget(root);

    statusBar()->showMessage(T(QStringLiteral("Ready — %1")).arg(controller_->backendName()));
    hotkeyHint_ = new QLabel(this);
    hotkeyHint_->setObjectName(QStringLiteral("Muted"));
    statusBar()->addPermanentWidget(hotkeyHint_);
    updateCaptureShortcut();

    connect(navGroup_, &QButtonGroup::idClicked, this, &MainWindow::showPage);
    connect(dashboard_, &DashboardPage::openLibraryRequested, this, [this] { showPage(2); });
    connect(libraryPage_, &LibraryPage::editRequested, this, &MainWindow::openEditor);
    connect(editorPage_, &EditorPage::backRequested, this, [this] { showPage(2); });
    connect(capturePage_, &CapturePage::hotkeyChanged, this, [this](const QString&) {
        updateCaptureShortcut();
    });
    connect(settingsPage_, &SettingsPage::languageChanged, this, &MainWindow::applyLanguage);

    connect(controller_, &AppController::statusMessage, this, &MainWindow::reportStatus);
    connect(controller_, &AppController::errorOccurred, this, [this](const QString& message) {
        reportStatus(T(QStringLiteral("Error: ")) + T(message));
        statusBar()->setStyleSheet(QStringLiteral("color: #FF5C7A;"));
    });
    connect(controller_, &AppController::captureStateChanged, this, [this](bool) {
        updateCaptureShortcut();
    });
    connect(controller_, &AppController::sampleSaved, this, [this](const SampleRecord& record) {
        statusBar()->setStyleSheet(QString());
        libraryPage_->refresh();
        Q_UNUSED(record);
    });
    connect(controller_, &AppController::hotkeyStateChanged, this,
            [this](bool active, const QString& message) {
                if (!active)
                    reportStatus(T(message));
            });

    showPage(0);
    navButtons_.first()->setChecked(true);
    translateWidgets(this);
}

void MainWindow::addNavButton(const QString& text, int pageIndex)
{
    auto* button = new QPushButton(T(text), this);
    button->setObjectName(QStringLiteral("NavButton"));
    button->setCheckable(true);
    button->setCursor(Qt::PointingHandCursor);
    navGroup_->addButton(button, pageIndex);
    navButtons_.append(button);
    navLayout_->addWidget(button);
}

void MainWindow::showPage(int pageIndex)
{
    stack_->setCurrentIndex(pageIndex);
    if (pageIndex == 2)
        libraryPage_->refresh();
    if (pageIndex == 4)
        soundboardPage_->refresh();
    if (pageIndex == 5)
        settingsPage_->refresh();
    if (pageIndex == 1)
        capturePage_->refresh();
    if (pageIndex == 0)
        dashboard_->refresh();
    translateWidgets(this);
}

void MainWindow::openEditor(qint64 sampleId)
{
    editorPage_->openSample(sampleId);
    stack_->setCurrentIndex(kEditorPage);
    for (QPushButton* button : navButtons_)
        button->setChecked(false);
}

void MainWindow::updateCaptureShortcut()
{
    if (captureShortcut_ != nullptr)
        delete captureShortcut_;
    captureShortcut_ = new QShortcut(
        QKeySequence::fromString(controller_->captureHotkey(), QKeySequence::PortableText), this);
    captureShortcut_->setContext(Qt::ApplicationShortcut);
    connect(captureShortcut_, &QShortcut::activated, controller_, &AppController::captureNow);
    if (hotkeyHint_ != nullptr) {
        hotkeyHint_->setText(T(QStringLiteral("%1  ·  %2"))
                                 .arg(controller_->isCapturing() ? T(QStringLiteral("capture on"))
                                                                 : T(QStringLiteral("capture off")),
                                      controller_->captureHotkey()));
    }
}

void MainWindow::applyLanguage()
{
    statusBar()->showMessage(T(QStringLiteral("Ready — %1")).arg(controller_->backendName()));
    translateWidgets(this);
    settingsPage_->refresh();
    capturePage_->refresh();
    updateCaptureShortcut();
}

void MainWindow::reportStatus(const QString& message)
{
    statusBar()->showMessage(T(message), 7000);
    statusBar()->setStyleSheet(QString());
}

} // namespace djv
