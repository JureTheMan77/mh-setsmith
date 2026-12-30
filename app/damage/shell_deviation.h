//
// The skill Precision, which makes the shots fly more or less straight.
//

#ifndef MHFU_APP_SHELL_DEVIATION_H
#define MHFU_APP_SHELL_DEVIATION_H

#include <set>

#include "threshold_ids.h"

namespace user_data {
    enum class shell_deviation {
        usual,
        down,
        up
    };

    // what the skill does to the fall and the sway of a bowgun, those of a bow are in the move_book; a test holds these against the CODE_VALUE
    namespace deviation_rules {
        inline constexpr double fall_down = 0.5;
        inline constexpr double sway_down = 0.3;
        inline constexpr double fall_up = 2;
        inline constexpr double sway_up = 3;
    } // deviation_rules

    [[nodiscard]] inline shell_deviation deviation_with(const std::set<int>& thresholds) {
        return thresholds.contains(threshold_ids::deviation_down) ? shell_deviation::down : thresholds.contains(threshold_ids::deviation_up) ? shell_deviation::up : shell_deviation::usual;
    }
} // user_data

#endif //MHFU_APP_SHELL_DEVIATION_H
