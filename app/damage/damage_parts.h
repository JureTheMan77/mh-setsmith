//
// The damage of a weapon in whole numbers that add up.
//

#ifndef MHFU_APP_DAMAGE_PARTS_H
#define MHFU_APP_DAMAGE_PARTS_H

#include <vector>

#include "damage_part.h"
#include "damage_result.h"

namespace user_data {
    // of a minute, in the order of damage_source, without the ones that change nothing; their sum is get_per_minute
    // every ammo and coating that was shot is on its own, its count is of the whole fight
    [[nodiscard]] std::vector<damage_part> parts_of(const damage_result& result);

    [[nodiscard]] int total_of(const std::vector<damage_part>& parts);
} // user_data

#endif //MHFU_APP_DAMAGE_PARTS_H
