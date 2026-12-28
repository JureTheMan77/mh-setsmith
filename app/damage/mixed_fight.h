//
// A fight that is spread over several targets.
//

#ifndef MHFU_APP_MIXED_FIGHT_H
#define MHFU_APP_MIXED_FIGHT_H

#include <utility>
#include <vector>

#include "damage_result.h"

namespace user_data {
    // every fight with its share of the time, its damage before the rank takes its part; the part is the one that takes the most, the attacks, the whetstones and the songs are of the best fight on it
    [[nodiscard]] damage_result mixed_fight(const std::vector<std::pair<double, damage_result>>& fights, double rank_damage = 1);
} // user_data

#endif //MHFU_APP_MIXED_FIGHT_H
