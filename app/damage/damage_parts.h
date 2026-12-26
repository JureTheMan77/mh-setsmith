//
// The damage of a weapon in whole numbers that add up.
//

#ifndef MHFU_APP_DAMAGE_PARTS_H
#define MHFU_APP_DAMAGE_PARTS_H

#include <vector>

#include "damage_part.h"
#include "damage_result.h"

namespace user_data {
    // in the order of damage_source, every ammo on its own, without the ones that change nothing; their sum is get_total
    [[nodiscard]] std::vector<damage_part> parts_of(const damage_result& result);

    [[nodiscard]] int total_of(const std::vector<damage_part>& parts);
} // user_data

#endif //MHFU_APP_DAMAGE_PARTS_H
