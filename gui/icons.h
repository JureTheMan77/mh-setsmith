#ifndef SETSMITH_ICONS_H
#define SETSMITH_ICONS_H

#include <QColor>
#include <QIcon>

#include "game_icons.h"
#include "search_session/weapon_attribute.h"

// the element icons, drawn here because the game has none; every other icon comes from the game (game_icons)
enum class element { fire, water, thunder, ice, dragon };

[[nodiscard]] QIcon element_icon(element kind);

// the drawn icon of an element, the mark of the game for a status
[[nodiscard]] QIcon attribute_icon(user_data::weapon_attribute kind, const game_icons& icons);

// the colour the window writes an element's value in beside its icon
[[nodiscard]] QColor element_color(element kind);

#endif //SETSMITH_ICONS_H
