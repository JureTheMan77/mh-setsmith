//
// One material of a cost: the item icon in the colour of the game and have/need.
//

#ifndef SETSMITH_MATERIAL_ITEM_H
#define SETSMITH_MATERIAL_ITEM_H

#include <functional>
#include <memory>
#include <optional>
#include <string>

#include <QWidget>

#include "search_session/loaded_game.h"

class game_icons;
#include "search_session/material_need.h"

// the player says how many of the item with the name the hunter has
using count_changed = std::function<void(const std::string& name, int count)>;

// mark_covered ticks and colours a material the hunter has enough of, without on_count the count cannot be changed;
// is_key puts a key or its room before the icon, nothing leaves no room
[[nodiscard]] QWidget* material_item(const user_data::material_need& material, const std::shared_ptr<const user_data::loaded_game>& game,
                                     std::shared_ptr<const game_icons> icons, bool mark_covered, std::optional<bool> is_key, count_changed on_count, QWidget* parent);

#endif //SETSMITH_MATERIAL_ITEM_H
