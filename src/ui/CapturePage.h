#pragma once

#include "core/WavFile.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QKeySequenceEdit;
class QLabel;
class QPushButton;

namespace djv {

class AppController;

class CapturePage : public QWidget
{
    Q_OBJECT

public:
    explicit CapturePage(AppController* controller, QWidget* parent = nullptr);

    void refresh();

signals:
    void hotkeyChanged(const QString& hotkey);

private:
    void refreshDevices();
    void updateState(bool capturing);
    void applySource(const QString& id);

    AppController* controller_;
    QComboBox* deviceCombo_ = nullptr;
    QComboBox* windowCombo_ = nullptr;
    QDoubleSpinBox* bufferSpin_ = nullptr;
    QComboBox* encodingCombo_ = nullptr;
    QKeySequenceEdit* hotkeyEdit_ = nullptr;
    QCheckBox* startOnLaunch_ = nullptr;
    QPushButton* toggleButton_ = nullptr;
    QLabel* stateLabel_ = nullptr;
    QLabel* backendLabel_ = nullptr;
    QLabel* hintLabel_ = nullptr;
};

} // namespace djv
