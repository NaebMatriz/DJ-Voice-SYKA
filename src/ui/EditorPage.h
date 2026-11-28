#pragma once

#include "core/AudioTypes.h"

#include <QWidget>

class QLabel;
class QPushButton;

namespace djv {

class AppController;
class WaveformWidget;

class EditorPage : public QWidget
{
    Q_OBJECT

public:
    explicit EditorPage(AppController* controller, QWidget* parent = nullptr);
    ~EditorPage() override;

    void openSample(qint64 sampleId);

signals:
    void backRequested();

private:
    void applyEdit(const QString& description);
    void playPreview();
    void saveCopy();
    void updateInfo();
    void cleanupPreview();

    AppController* controller_;
    WaveformWidget* wave_ = nullptr;
    QLabel* titleLabel_ = nullptr;
    QLabel* infoLabel_ = nullptr;
    QLabel* selectionLabel_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QPushButton* trimButton_ = nullptr;
    QPushButton* normalizeButton_ = nullptr;
    QPushButton* fadeInButton_ = nullptr;
    QPushButton* fadeOutButton_ = nullptr;
    QPushButton* saveButton_ = nullptr;

    PcmBuffer buffer_;
    qint64 sampleId_ = -1;
    QString sampleName_;
    QString previewPath_;
};

} // namespace djv
