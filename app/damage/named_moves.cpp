#include "named_moves.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

namespace user_data {
    const weapon_move& move_named(const std::vector<weapon_move>& moves, const std::string_view name) {
        const auto found = std::ranges::find(moves, name, &weapon_move::get_name);
        if (found == moves.end()) {
            throw std::runtime_error(std::format("The game data has no move {}", name));
        }
        return *found;
    }

    double frames_between(const std::vector<weapon_move>& moves, const std::string_view from, const std::string_view to) {
        const std::vector<move_next>& next = move_named(moves, from).get_next();
        const auto found = std::ranges::find_if(next, [&](const move_next& one) { return moves.at(one.get_to()).get_name() == to; });
        if (found == next.end()) {
            throw std::runtime_error(std::format("The game data has no way from {} to {}", from, to));
        }
        return found->get_at() / units_in_frame;
    }

    double frames_at_speed(const std::vector<weapon_move>& moves, const std::string_view from, const std::string_view to, const double speed) {
        // the last frame is the one in which the animation is past its end
        return std::floor((frames_between(moves, from, to) - 1) / speed) + 1;
    }
} // user_data
