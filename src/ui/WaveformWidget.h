#pragma once

#include "core/AudioTypes.h"

#include <QWidget>

namespace djv {

/// Waveform display with a draggable time selection, used by the editor.
class WaveformWidget : public QWidget
{
    Q_OBJECT

public:
    explicit WaveformWidget(QWidget* parent = nullptr);

    void setBuffer(const PcmBuffer& buffer);
    void clear();

    void setSelection(int64_t startFrame, int64_t endFrame);
    void clearSelection();
    bool hasSelection() const;
    int64_t selectionStart() const;
    int64_t selectionEnd() const;

    int64_t totalFrames() const;

    QSize sizeHint() const override;

signals:
    void selectionChanged();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    int64_t frameAtPosition(int x) const;
    int xForFrame(int64_t frame) const;

    PcmBuffer buffer_;
    std::vector<float> peaks_; ///< cached max amplitude per pixel column
    int cachedWidth_ = 0;

    bool selecting_ = false;
    int dragOriginX_ = 0;
    int64_t selectionStart_ = 0;
    int64_t selectionEnd_ = 0;
};

} // namespace djv
