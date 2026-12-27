//
// Finds the moves of a class by the names the import gives them.
//

#ifndef MHFU_APP_NAMED_MOVES_H
#define MHFU_APP_NAMED_MOVES_H

#include <string_view>
#include <vector>

#include "weapon_move.h"

namespace user_data {
    inline constexpr double units_in_frame = 2; // of an animation

    // runtime_error when there is none
    [[nodiscard]] const weapon_move& move_named(const std::vector<weapon_move>& moves, std::string_view name);

    // the frames from the start of a move until the other one can follow, runtime_error when it cannot
    [[nodiscard]] double frames_between(const std::vector<weapon_move>& moves, std::string_view from, std::string_view to);
    // the same for a move that plays faster or slower up to its end, in whole frames
    [[nodiscard]] double frames_at_speed(const std::vector<weapon_move>& moves, std::string_view from, std::string_view to, double speed);
} // user_data

#endif //MHFU_APP_NAMED_MOVES_H
