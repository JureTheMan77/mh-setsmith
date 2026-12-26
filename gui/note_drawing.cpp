#include "note_drawing.h"

#include <QPainter>
#include <QPen>

namespace {
    constexpr int HEAD_WIDTH = 9;
    constexpr int HEAD_HEIGHT = 7;
    constexpr int STEM = 9; // above the middle of the head
    constexpr int GAP = 4;
    constexpr int HEIGHT = 16;
}

QSize notes_size(const std::size_t count) {
    const int notes = static_cast<int>(count);
    return {notes == 0 ? 0 : notes * (HEAD_WIDTH + 1) + (notes - 1) * GAP, HEIGHT};
}

void draw_notes(QPainter& painter, const QRect& place, const std::vector<QColor>& notes, const QColor& outline) {
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    int left = place.left();
    const int top = place.top() + (place.height() - HEIGHT) / 2;
    for (const QColor& note : notes) {
        const QRectF head(left + 0.5, top + HEIGHT - HEAD_HEIGHT - 0.5, HEAD_WIDTH - 1, HEAD_HEIGHT - 1);
        painter.fillRect(QRect(left + HEAD_WIDTH - 1, top + HEIGHT - HEAD_HEIGHT / 2 - 1 - STEM, 1, STEM), outline);
        painter.setPen(QPen(outline, 1));
        painter.setBrush(note);
        painter.drawEllipse(head);
        left += HEAD_WIDTH + 1 + GAP;
    }
    painter.restore();
}
