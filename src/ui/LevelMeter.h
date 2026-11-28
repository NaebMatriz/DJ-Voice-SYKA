#pragma once

#include <QWidget>

namespace djv {

/// Horizontal peak meter with a dB scale and a short hold indicator.
class LevelMeter : public QWidget
{
    Q_OBJECT

public:
    explicit LevelMeter(QWidget* parent = nullptr);

    void setLevel(float linearPeak);
    void setActive(bool active);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    float level_ = 0.0f;
    float displayLevel_ = 0.0f;
    float peakHold_ = 0.0f;
    bool active_ = false;
};

} // namespace djv
