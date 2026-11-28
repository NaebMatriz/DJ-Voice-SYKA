#pragma once

#include <QWidget>

class QLabel;
class QListWidget;
class QPushButton;
class QSlider;

namespace djv {

class AppController;
class LevelMeter;

class DashboardPage : public QWidget
{
    Q_OBJECT

public:
    explicit DashboardPage(AppController* controller, QWidget* parent = nullptr);

    void refresh();

signals:
    void openLibraryRequested();

private:
    void updateCaptureState(bool capturing);
    void updateBufferLabel();

    AppController* controller_;
    LevelMeter* meter_ = nullptr;
    QPushButton* captureButton_ = nullptr;
    QLabel* stateChip_ = nullptr;
    QLabel* hotkeyLabel_ = nullptr;
    QLabel* bufferValue_ = nullptr;
    QLabel* recentEmpty_ = nullptr;
    QSlider* bufferSlider_ = nullptr;
    QListWidget* recent_ = nullptr;
};

} // namespace djv
