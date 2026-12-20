//
// What a hunter of a save has, in the names of the game data.
//

#ifndef MHFU_APP_OWNED_FROM_SAVE_H
#define MHFU_APP_OWNED_FROM_SAVE_H

#include "data_structures/bowgun_state.h"
#include "data_structures/weapon_class.h"
#include "hunter_block.h"
#include "search_session/loaded_game.h"
#include "user_data/owned_list.h"

namespace save_game {
    // +4 of a bowgun entry: stage in the low nibble, 0x10 silencer, 0x20 the barrel, 0x40 zoom scope, 0x80 shield; save_error damaged for no state of the game
    [[nodiscard]] data_structures::bowgun_state bowgun_state_of(int field4, data_structures::weapon_class weapon_class);

    // save_error unknown_equipment for a piece or weapon the game data does not have; items that are neither material nor decoration are left out
    [[nodiscard]] user_data::owned_list owned_from(const hunter_block& hunter, const user_data::loaded_game& game);
}

#endif //MHFU_APP_OWNED_FROM_SAVE_H
