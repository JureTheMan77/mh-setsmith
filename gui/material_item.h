//
// One material of a cost: the item icon in the colour of the game and have/need.
//

#ifndef SETSMITH_MATERIAL_ITEM_H
#define SETSMITH_MATERIAL_ITEM_H

#include <memory>

#include <QWidget>

#include "search_session/loaded_game.h"

class game_icons;
#include "search_session/material_need.h"

// mark_covered ticks and colours a material the hunter has enough of
[[nodiscard]] QWidget* material_item(const user_data::material_need& material, const std::shared_ptr<const user_data::loaded_game>& game,
                                     std::shared_ptr<const game_icons> icons, bool mark_covered, QWidget* parent);

#endif //SETSMITH_MATERIAL_ITEM_H
