#include "sharpness_drawing.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>

#include <QColor>
#include <QPainter>

namespace {
    constexpr int UNITS = 450; // the longest bar of the game
    constexpr int UNITS_PER_PIXEL = 2;
    constexpr int BORDER = 1;
    constexpr int COLOURS_HEIGHT = 9;
    constexpr int FRAME_OUTSIDE = 3; // the frame above and below the bar
    constexpr int GLOW = 4;

    // red, orange, yellow, green, blue, white, purple
    constexpr std::array<QRgb, 7> COLOURS = {0xFFC8283C, 0xFFE07028, 0xFFE8D03C, 0xFF50C832, 0xFF3C78E8, 0xFFF4F4F4, 0xFFB450E6};
    constexpr QRgb EMPTY = 0xFF111111;
    constexpr QRgb EDGE = 0xFF8A7A50;
    constexpr QRgb GAINED = 0xFFFFFFFF;
    constexpr QRgb LOST = 0xFFFF4A50;
    constexpr QRgb OUTLINE = 0xFF5A5A5A;

    void draw_frame(QPainter& painter, const QRectF& frame, const QColor& colour, const bool outlined) {
        painter.setBrush(Qt::NoBrush);
        // the glow fades outwards, only outside the frame so that the colours stay as they are
        for (int step = GLOW; step >= 1; step--) {
            QColor glow = colour;
            glow.setAlphaF(0.55F * static_cast<float>(GLOW + 1 - step) / static_cast<float>(GLOW + 1));
            painter.setPen(QPen(glow, 1));
            painter.drawRoundedRect(frame.adjusted(-step, -step, step, step), 1 + step, 1 + step);
        }
        if (outlined) {
            painter.setPen(QPen(QColor::fromRgb(OUTLINE), 1));
            painter.drawRoundedRect(frame.adjusted(-1, -1, 1, 1), 2, 2);
        }
        painter.setPen(QPen(colour, 1));
        painter.drawRoundedRect(frame, 1, 1);
    }
}

QColor sharpness_colour(const int colour) {
    return QColor::fromRgb(COLOURS.at(static_cast<std::size_t>(colour)));
}

QSize sharpness_bar_size() {
    return {UNITS / UNITS_PER_PIXEL + 2 * BORDER, COLOURS_HEIGHT + 2 * BORDER};
}

QSize sharpness_size() {
    const int room = FRAME_OUTSIDE + GLOW + 1;
    return sharpness_bar_size() + QSize(room, 2 * room);
}

void draw_sharpness(QPainter& painter, const QRect& bar, const std::array<int, 7>& lengths, const int change, const bool dark) {
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF inside = QRectF(bar).adjusted(BORDER, BORDER, -BORDER, -BORDER);
    const auto place = [&](const int units) { return inside.left() + inside.width() * units / UNITS; };
    painter.fillRect(QRectF(bar), QColor::fromRgb(EDGE));
    painter.fillRect(inside, QColor::fromRgb(EMPTY));
    int start = 0;
    for (std::size_t colour = 0; colour < lengths.size(); colour++) {
        const int end = std::min(start + lengths.at(colour), UNITS);
        painter.fillRect(QRectF(QPointF(place(start), inside.top()), QPointF(place(end), inside.bottom())), QColor::fromRgb(COLOURS.at(colour)));
        start = end;
    }
    if (change != 0) {
        const int first = change > 0 ? start - change : start;
        const QRectF frame(QPointF(place(first) - 0.5, bar.top() - FRAME_OUTSIDE + 0.5), QPointF(place(first + std::abs(change)) + 0.5, bar.bottom() + 1 + FRAME_OUTSIDE - 0.5));
        draw_frame(painter, frame, QColor::fromRgb(change > 0 ? GAINED : LOST), change > 0 && !dark);
    }
    painter.restore();
}
