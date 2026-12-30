//
// The tooltip that adds up the damage of a weapon
//

#ifndef SETSMITH_DAMAGE_TIP_H
#define SETSMITH_DAMAGE_TIP_H

#include <memory>

#include "search_session/loaded_game.h"
#include "shown_gear.h"
#include "tip_window.h"

class game_icons;

class damage_tip : public tip_window {
    Q_OBJECT

public:
    // the weapon and the icons of ammo and coatings need the game, icons may not be null
    damage_tip(const shown_damage& damage, const user_data::loaded_game* game, const std::shared_ptr<const game_icons>& icons, QWidget* parent);
};

#endif //SETSMITH_DAMAGE_TIP_H
