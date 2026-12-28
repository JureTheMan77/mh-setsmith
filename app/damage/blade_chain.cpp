#include "blade_chain.h"

#include <optional>
#include <stdexcept>

#include "best_cycle.h"
#include "blade_steps.h"

namespace user_data {
    chain blade_chain(const step_book& known, const int colour, const double frames_of_wear) {
        const std::vector<move_edge>& steps = known.of(colour);
        std::optional<std::vector<std::size_t>> circle = best_cycle(steps, frames_of_wear);
        if (!circle) {
            throw std::runtime_error("The game data has no chain of attacks for the weapon");
        }
        return chain_of(std::move(*circle), steps, known.get_moves());
    }
} // user_data
