#pragma once

#include <QWidget>

class QLabel;
class QSlider;

namespace djv {

class AppController;

class SettingsPage : public QWidget
{
    Q_OBJECT

public:
    explicit SettingsPage(AppController* controller, QWidget* parent = nullptr);

    void refresh();

private:
    AppController* controller_;
    QLabel* hotkeyStatus_ = nullptr;
    QLabel* storageLabel_ = nullptr;
    QSlider* volumeSlider_ = nullptr;
};

} // namespace djv
