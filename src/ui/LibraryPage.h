#pragma once

#include <QWidget>

class QComboBox;
class QLineEdit;
class QListWidget;
class QPushButton;

namespace djv {

class AppController;

class LibraryPage : public QWidget
{
    Q_OBJECT

public:
    explicit LibraryPage(AppController* controller, QWidget* parent = nullptr);

    void refresh();

signals:
    void editRequested(qint64 sampleId);

private:
    qint64 selectedSampleId() const;
    void updateButtons();

    AppController* controller_;
    QLineEdit* search_ = nullptr;
    QComboBox* sort_ = nullptr;
    QListWidget* list_ = nullptr;
    QPushButton* playButton_ = nullptr;
    QPushButton* stopButton_ = nullptr;
    QPushButton* editButton_ = nullptr;
    QPushButton* renameButton_ = nullptr;
    QPushButton* favoriteButton_ = nullptr;
    QPushButton* deleteButton_ = nullptr;
};

} // namespace djv
