#ifndef SETSMITH_ICONS_H
#define SETSMITH_ICONS_H

#include <QIcon>

#include "game_icons.h"
#include "search_session/weapon_attribute.h"

// the element icons, drawn here in the style of the status marks because the game has none; every other icon comes from the game (game_icons)
enum class element { fire, water, thunder, ice, dragon };

[[nodiscard]] QIcon element_icon(element kind);

// a small key beside a material that unlocks a recipe, 16 high
inline constexpr int KEY_MARK_WIDTH = 10;
[[nodiscard]] QPixmap key_mark(qreal ratio);

// a small lock on what the hunter cannot get yet, 16 high with the lock at the bottom, the little one for icons of 16
inline constexpr int LOCK_MARK_WIDTH = 10;
inline constexpr int LITTLE_LOCK_WIDTH = 7;
[[nodiscard]] QPixmap lock_mark(bool little, qreal ratio);

// the drawn icon of an element, the mark of the game for a status
[[nodiscard]] QIcon attribute_icon(user_data::weapon_attribute kind, const game_icons& icons);

#endif //SETSMITH_ICONS_H
