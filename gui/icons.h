#ifndef SETSMITH_ICONS_H
#define SETSMITH_ICONS_H

#include <QColor>
#include <QIcon>

#include "search_session/weapon_attribute.h"

// the element and status icons, drawn here; the icons of pieces, weapons and decorations come from the game (game_icons)
enum class element { fire, water, thunder, ice, dragon, poison, paralysis, sleep };

[[nodiscard]] element element_of(user_data::weapon_attribute kind);

[[nodiscard]] QIcon element_icon(element kind);

// the colour the window writes an element's value in beside its icon
[[nodiscard]] QColor element_color(element kind);

#endif //SETSMITH_ICONS_H
