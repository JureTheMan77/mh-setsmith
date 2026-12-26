//
// The chain of attacks that does the most damage in a time when it is repeated.
//

#ifndef MHFU_APP_BEST_CYCLE_H
#define MHFU_APP_BEST_CYCLE_H

#include <cstddef>
#include <optional>
#include <vector>

#include "move_edge.h"

namespace user_data {
    // The places of the steps in the order they are made, nothing when no chain comes back to its start or none takes time.
    // Every unit of wear costs so many frames more, what a gauge gains counts as so much damage.
    [[nodiscard]] std::optional<std::vector<std::size_t>> best_cycle(const std::vector<move_edge>& steps, double frames_of_wear = 0, double damage_of_gauge = 0);
} // user_data

#endif //MHFU_APP_BEST_CYCLE_H
