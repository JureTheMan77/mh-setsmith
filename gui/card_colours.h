//
// Colours the window sets itself, each lightened or darkened until it reaches WCAG AA on every ground of its surface.
//

#ifndef SETSMITH_CARD_COLOURS_H
#define SETSMITH_CARD_COLOURS_H

#include <span>
#include <vector>

#include <QColor>
#include <QPalette>

// text, and the border of a badge that is text too
constexpr double TEXT_CONTRAST = 4.5;
// borders, lines and icons
constexpr double GRAPHIC_CONTRAST = 3.0;

// the grey a card lays over the window, at rest and under the mouse
constexpr double CARD_TINT = 0.07;
constexpr double CARD_HOVER_TINT = 0.13;

// how much of its hue a notice lays over the window
constexpr double NOTICE_TINT = 0.15;

// the WCAG 2 contrast ratio
[[nodiscard]] double contrast_ratio(const QColor& first, const QColor& second);

// what a colour stands on, some themes have a dark window with white lists and no colour shows on both
enum class surface {
    window, // with the pane of a tab and a card at rest and under the mouse
    view // the rows of a list or table
};

[[nodiscard]] std::vector<QColor> grounds(const QPalette& palette, surface on = surface::window);

// the hue with the lightness nearest its own that reaches the minimum on every ground, else the one that comes closest
[[nodiscard]] QColor readable(const QColor& hue, std::span<const QColor> grounds, double minimum);

// the ground with a share of the hue mixed in
[[nodiscard]] QColor blended(const QColor& ground, const QColor& hue, double share);

// labels and secondary text
[[nodiscard]] QColor muted_colour(const QPalette& palette, surface on = surface::window);

// a good value, a material the hunter has enough of
[[nodiscard]] QColor good_colour(const QPalette& palette, surface on = surface::window);

// a bad value, a penalty, a piece left out
[[nodiscard]] QColor bad_colour(const QPalette& palette, surface on = surface::window);

// a warning
[[nodiscard]] QColor warn_colour(const QPalette& palette, surface on = surface::window);

// text buttons that open a part
[[nodiscard]] QColor link_colour(const QPalette& palette, surface on = surface::window);

// the border of a chosen node
[[nodiscard]] QColor highlight_colour(const QPalette& palette, surface on = surface::window);

// lines and the border of a plain node or box
[[nodiscard]] QColor line_colour(const QPalette& palette, surface on = surface::window);

#endif //SETSMITH_CARD_COLOURS_H
