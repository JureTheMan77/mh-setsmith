#include "notice_colours.h"

#include <array>
#include <utility>

#include "card_colours.h"

notice_colours::notice_colours(QColor ground, QColor border, QColor text) : ground(std::move(ground)), border(std::move(border)), text(std::move(text)) {
}

notice_colours notice_colours::of(const notice_kind kind, const QPalette& palette) {
    const QColor hue = kind == notice_kind::error ? bad_colour(palette) : kind == notice_kind::warning ? warn_colour(palette) : palette.color(QPalette::Highlight);
    const QColor window = palette.color(QPalette::Window);
    const QColor ground = blended(window, hue, NOTICE_TINT);
    // the border parts the notice from the window outside and lies on its own ground inside
    const std::array<QColor, 2> sides = {ground, window};
    const std::array<QColor, 1> inside = {ground};
    return {ground, readable(hue, sides, GRAPHIC_CONTRAST), readable(palette.color(QPalette::WindowText), inside, TEXT_CONTRAST)};
}
