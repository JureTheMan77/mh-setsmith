#ifndef SETSMITH_SHARPNESS_DRAWING_H
#define SETSMITH_SHARPNESS_DRAWING_H

#include <array>

#include <QRect>
#include <QSize>

class QColor;
class QPainter;

// 0 red to 6 purple
[[nodiscard]] QColor sharpness_colour(int colour);

// the bar alone, 2 units of the lengths take a pixel
[[nodiscard]] QSize sharpness_bar_size();

// with the room for the frame and its glow; none on the left, where no weapon has a frame
[[nodiscard]] QSize sharpness_size();

// The lengths of the colours, red first. The change is that of weapon_in_set: a white frame around what
// the skills add and a red one around what they take, both reach outside the bar. The white one has a
// dark line around it on a light ground.
void draw_sharpness(QPainter& painter, const QRect& bar, const std::array<int, 7>& lengths, int change, bool dark);

#endif //SETSMITH_SHARPNESS_DRAWING_H
