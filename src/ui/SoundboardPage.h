#pragma once

#include <QStringList>
#include <QWidget>

#include <array>

class QLabel;
class QPushButton;

namespace djv {

class AppController;

class SoundboardPage : public QWidget
{
    Q_OBJECT

public:
    explicit SoundboardPage(AppController* controller, QWidget* parent = nullptr);

    void refresh();

private:
    QString padKey(int pad) const;
    void setPadKey(int pad, const QString& key);
    void assignSample(int pad);
    void changeHotkey(int pad);
    void clearPad(int pad);

    AppController* controller_;
    std::array<QPushButton*, 9> pads_{};
    QStringList padKeys_;
    QLabel* hint_ = nullptr;
};

} // namespace djv
