//
// The notes of a hunting horn, a coloured head on a stem for each
//

#ifndef SETSMITH_NOTE_DRAWING_H
#define SETSMITH_NOTE_DRAWING_H

#include <cstddef>
#include <vector>

#include <QColor>
#include <QRect>
#include <QSize>

class QPainter;

[[nodiscard]] QSize notes_size(std::size_t count);

// from the left of the place, in the middle of its height; the outline and the stem show a head of any colour on the ground
void draw_notes(QPainter& painter, const QRect& place, const std::vector<QColor>& notes, const QColor& outline);

#endif //SETSMITH_NOTE_DRAWING_H
