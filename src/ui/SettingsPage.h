#pragma once

#include <QWidget>

class QComboBox;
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

signals:
    void languageChanged();

private:
    AppController* controller_;
    QLabel* hotkeyStatus_ = nullptr;
    QLabel* storageLabel_ = nullptr;
    QSlider* volumeSlider_ = nullptr;
    QComboBox* languageCombo_ = nullptr;
    QLabel* aboutLabel_ = nullptr;
};

} // namespace djv
