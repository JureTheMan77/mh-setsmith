//
// The notes of a hunting horn, the note of the game in the colour of each
//

#ifndef SETSMITH_NOTE_DRAWING_H
#define SETSMITH_NOTE_DRAWING_H

#include <cstddef>
#include <vector>

#include <QColor>
#include <QRect>
#include <QSize>

class QPainter;
class game_icons;

[[nodiscard]] QSize notes_size(std::size_t count);

// from the left of the place, in the middle of its height
void draw_notes(QPainter& painter, const QRect& place, const std::vector<QColor>& notes, const game_icons& icons);

#endif //SETSMITH_NOTE_DRAWING_H
