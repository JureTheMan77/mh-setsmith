//
// What a card offers for its weapon: weapons to swap in and the way from a weapon of its tree.
//

#ifndef MHFU_APP_WEAPON_CHOICE_H
#define MHFU_APP_WEAPON_CHOICE_H

#include <optional>
#include <vector>

#include "data_structures/weapon_tree.h"
#include "user_data/weapon_path.h"

namespace user_data {
    // weapons of the hunter's kind with at least this many slots, by name as the form lists them
    [[nodiscard]] std::vector<data_structures::weapon> swap_weapons(const data_structures::weapon_tree& weapons, bool ranged, int min_slots);

    // on the first chain to the weapon that passes the start; nothing when the start is not obtained that way or not on a chain
    [[nodiscard]] std::optional<weapon_path> path_from(const data_structures::weapon_tree& weapons, int weapon_id, int start_id, data_structures::step_kind start);
} // user_data

#endif //MHFU_APP_WEAPON_CHOICE_H
