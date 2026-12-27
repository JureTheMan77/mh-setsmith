#include "note_drawing.h"

#include <QPainter>

#include "game_icons.h"

namespace {
    // the size of the game's picture
    constexpr int WIDTH = 12;
    constexpr int HEIGHT = 16;
    constexpr int GAP = 2;
}

QSize notes_size(const std::size_t count) {
    const int notes = static_cast<int>(count);
    return {notes == 0 ? 0 : notes * WIDTH + (notes - 1) * GAP, HEIGHT};
}

void draw_notes(QPainter& painter, const QRect& place, const std::vector<QColor>& notes, const game_icons& icons) {
    QPoint at(place.left(), place.top() + (place.height() - HEIGHT) / 2);
    for (const QColor& note : notes) {
        painter.drawPixmap(at, icons.note(note, HEIGHT, painter.device()->devicePixelRatio()));
        at.rx() += WIDTH + GAP;
    }
}
