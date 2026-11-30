#pragma once

#include <QMainWindow>
#include <QVector>

class QButtonGroup;
class QLabel;
class QPushButton;
class QShortcut;
class QStackedWidget;
class QVBoxLayout;

namespace djv {

class AppController;
class CapturePage;
class DashboardPage;
class EditorPage;
class LibraryPage;
class SettingsPage;
class SoundboardPage;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(AppController* controller, QWidget* parent = nullptr);

private:
    void addNavButton(const QString& text, int pageIndex);
    void showPage(int pageIndex);
    void openEditor(qint64 sampleId);
    void updateCaptureShortcut();
    void reportStatus(const QString& message);
    void applyLanguage();

    AppController* controller_;
    QStackedWidget* stack_ = nullptr;
    QButtonGroup* navGroup_ = nullptr;
    QVBoxLayout* navLayout_ = nullptr;
    QVector<QPushButton*> navButtons_;
    DashboardPage* dashboard_ = nullptr;
    CapturePage* capturePage_ = nullptr;
    LibraryPage* libraryPage_ = nullptr;
    EditorPage* editorPage_ = nullptr;
    SoundboardPage* soundboardPage_ = nullptr;
    SettingsPage* settingsPage_ = nullptr;
    QLabel* hotkeyHint_ = nullptr;
    QShortcut* captureShortcut_ = nullptr;
};

} // namespace djv
