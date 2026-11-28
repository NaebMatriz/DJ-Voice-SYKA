#include "ui/WaveformWidget.h"

#include "ui/Theme.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace djv {

WaveformWidget::WaveformWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(160);
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void WaveformWidget::setBuffer(const PcmBuffer& buffer)
{
    buffer_ = buffer;
    peaks_.clear();
    cachedWidth_ = 0;
    selectionStart_ = 0;
    selectionEnd_ = buffer.frames();
    update();
}

void WaveformWidget::clear()
{
    buffer_ = {};
    peaks_.clear();
    cachedWidth_ = 0;
    selectionStart_ = 0;
    selectionEnd_ = 0;
    update();
}

void WaveformWidget::setSelection(int64_t startFrame, int64_t endFrame)
{
    if (startFrame > endFrame)
        std::swap(startFrame, endFrame);
    selectionStart_ = std::clamp<int64_t>(startFrame, 0, buffer_.frames());
    selectionEnd_ = std::clamp<int64_t>(endFrame, selectionStart_, buffer_.frames());
    update();
    emit selectionChanged();
}

void WaveformWidget::clearSelection()
{
    selectionStart_ = 0;
    selectionEnd_ = buffer_.frames();
    update();
    emit selectionChanged();
}

bool WaveformWidget::hasSelection() const
{
    return selectionEnd_ > selectionStart_;
}

int64_t WaveformWidget::selectionStart() const
{
    return selectionStart_;
}

int64_t WaveformWidget::selectionEnd() const
{
    return selectionEnd_;
}

int64_t WaveformWidget::totalFrames() const
{
    return buffer_.frames();
}

QSize WaveformWidget::sizeHint() const
{
    return {720, 220};
}

int64_t WaveformWidget::frameAtPosition(int x) const
{
    const int64_t frames = buffer_.frames();
    if (frames <= 0 || width() <= 0)
        return 0;
    const int clamped = std::clamp(x, 0, width() - 1);
    return static_cast<int64_t>(static_cast<double>(clamped) / width() * frames);
}

int WaveformWidget::xForFrame(int64_t frame) const
{
    const int64_t frames = buffer_.frames();
    if (frames <= 0 || width() <= 0)
        return 0;
    return static_cast<int>(static_cast<double>(frame) / frames * width());
}

void WaveformWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false);

    const QRectF area = rect();
    QPainterPath background;
    background.addRoundedRect(area, 10, 10);
    painter.fillPath(background, QColor(QStringLiteral("#11161D")));

    if (buffer_.empty() || buffer_.format.channels <= 0) {
        painter.setPen(QColor(theme::mutedColor()));
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("Load a sample to see its waveform"));
        return;
    }

    const int channels = buffer_.format.channels;
    const int columns = width();
    if (cachedWidth_ != columns || peaks_.size() != static_cast<size_t>(columns)) {
        peaks_.assign(static_cast<size_t>(columns), 0.0f);
        const int64_t frames = buffer_.frames();
        for (int x = 0; x < columns; ++x) {
            const int64_t from = static_cast<int64_t>(static_cast<double>(x) / columns * frames);
            const int64_t to = std::max<int64_t>(
                from + 1, static_cast<int64_t>(static_cast<double>(x + 1) / columns * frames));
            const int64_t step = std::max<int64_t>(1, (to - from) / 64);
            float peak = 0.0f;
            for (int64_t frame = from; frame < to; frame += step) {
                for (int ch = 0; ch < channels; ++ch)
                    peak = std::max(peak, std::fabs(buffer_.samples[static_cast<size_t>(frame * channels + ch)]));
            }
            peaks_[static_cast<size_t>(x)] = peak;
        }
        cachedWidth_ = columns;
    }

    const double center = area.center().y();
    const double halfHeight = area.height() * 0.5 - 6.0;

    painter.setPen(QPen(QColor(QStringLiteral("#1F2731")), 1));
    painter.drawLine(QPointF(area.left(), center), QPointF(area.right(), center));

    painter.setPen(QPen(QColor(theme::accentColor()), 1));
    for (int x = 0; x < columns; ++x) {
        const double amplitude = std::min(1.0, static_cast<double>(peaks_[static_cast<size_t>(x)]))
                                 * halfHeight;
        if (amplitude < 0.5)
            continue;
        painter.drawLine(QPointF(x, center - amplitude), QPointF(x, center + amplitude));
    }

    if (hasSelection()) {
        const int left = xForFrame(selectionStart_);
        const int right = xForFrame(selectionEnd_);
        QColor overlay(theme::accentColor());
        overlay.setAlpha(34);
        painter.fillRect(QRect(left, 0, std::max(1, right - left), height()), overlay);
        painter.setPen(QPen(QColor(theme::accentColor()), 1));
        painter.drawLine(left, 0, left, height());
        painter.drawLine(right, 0, right, height());
    }
}

void WaveformWidget::mousePressEvent(QMouseEvent* event)
{
    if (buffer_.empty() || event->button() != Qt::LeftButton)
        return;
    selecting_ = true;
    dragOriginX_ = static_cast<int>(event->position().x());
    selectionStart_ = frameAtPosition(dragOriginX_);
    selectionEnd_ = selectionStart_;
    update();
}

void WaveformWidget::mouseMoveEvent(QMouseEvent* event)
{
    if (!selecting_)
        return;
    const int64_t frame = frameAtPosition(static_cast<int>(event->position().x()));
    selectionStart_ = std::min(frameAtPosition(dragOriginX_), frame);
    selectionEnd_ = std::max(frameAtPosition(dragOriginX_), frame);
    update();
    emit selectionChanged();
}

void WaveformWidget::mouseReleaseEvent(QMouseEvent* event)
{
    Q_UNUSED(event);
    if (!selecting_)
        return;
    selecting_ = false;
    if (selectionEnd_ - selectionStart_ < buffer_.format.sampleRate / 200)
        clearSelection();
    else
        emit selectionChanged();
}

} // namespace djv
