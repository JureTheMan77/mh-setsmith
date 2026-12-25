//
// The ways to the weapon of a card, for the table the player picks one from.
//

#ifndef MHFU_APP_WEAPON_WAYS_H
#define MHFU_APP_WEAPON_WAYS_H

#include <vector>

#include "cost_row.h"
#include "data_structures/weapon_tree.h"
#include "user_data/owned_list.h"
#include "weapon_way.h"

namespace user_data {
    // the way the cost takes on its own is first, then by price, draws last; empty when the hunter has the weapon
    [[nodiscard]] std::vector<weapon_way> weapon_ways(const data_structures::weapon_tree& weapons, const cost_row& row, const owned_list& owned);
} // user_data

#endif //MHFU_APP_WEAPON_WAYS_H
