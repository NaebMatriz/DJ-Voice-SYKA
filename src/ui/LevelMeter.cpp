#include "ui/LevelMeter.h"

#include "ui/Theme.h"

#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace djv {

namespace {
float toDisplay(float linear)
{
    const float db = 20.0f * std::log10(std::max(linear, 1e-5f));
    return std::clamp((db + 60.0f) / 60.0f, 0.0f, 1.0f);
}
} // namespace

LevelMeter::LevelMeter(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(28);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void LevelMeter::setLevel(float linearPeak)
{
    level_ = std::clamp(linearPeak, 0.0f, 1.0f);
    const float display = toDisplay(level_);
    displayLevel_ = display > displayLevel_ ? display : displayLevel_ * 0.72f + display * 0.28f;
    peakHold_ = std::max(peakHold_ * 0.985f, display);
    update();
}

void LevelMeter::setActive(bool active)
{
    active_ = active;
    if (!active) {
        level_ = 0.0f;
        displayLevel_ = 0.0f;
        peakHold_ = 0.0f;
    }
    update();
}

QSize LevelMeter::sizeHint() const
{
    return {320, 28};
}

void LevelMeter::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF track = rect().adjusted(0, 6, 0, -6);
    QPainterPath background;
    background.addRoundedRect(track, track.height() / 2.0, track.height() / 2.0);
    painter.fillPath(background, QColor(QStringLiteral("#1B222C")));

    const double width = track.width() * displayLevel_;
    if (width > 1.0) {
        QLinearGradient gradient(track.topLeft(), track.topRight());
        gradient.setColorAt(0.0, QColor(theme::successColor()));
        gradient.setColorAt(0.75, QColor(QStringLiteral("#F5C451")));
        gradient.setColorAt(1.0, QColor(theme::dangerColor()));

        QPainterPath level;
        level.addRoundedRect(QRectF(track.left(), track.top(), width, track.height()),
                             track.height() / 2.0, track.height() / 2.0);
        painter.fillPath(level, gradient);
    }

    if (active_ && peakHold_ > 0.01) {
        const double x = track.left() + track.width() * peakHold_;
        painter.setPen(QPen(QColor(QStringLiteral("#E9EEF6")), 2));
        painter.drawLine(QPointF(x, track.top()), QPointF(x, track.bottom()));
    }

    if (!active_) {
        painter.setPen(QColor(theme::mutedColor()));
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("capture is off"));
    }
}

} // namespace djv
