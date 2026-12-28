//
// A whole fight, spread over several targets.
//

#ifndef MHFU_APP_MIXED_FIGHT_H
#define MHFU_APP_MIXED_FIGHT_H

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "course_result.h"
#include "damage_result.h"

namespace user_data {
    // one shot of a status_load on every option
    struct load_shot {
        std::string name;
        int charge;
        double frames;
        std::vector<damage_split> damage;
    };

    // The fights are on the options of the course, before the rank takes its part. The part is the one that takes the most, the attacks, the whetstones and the songs are of the best fight on it.
    [[nodiscard]] damage_result mixed_fight(const std::vector<std::pair<std::size_t, damage_result>>& fights, const course_result& course, const std::vector<load_shot>& loads = {});
} // user_data

#endif //MHFU_APP_MIXED_FIGHT_H
