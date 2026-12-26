#include "blade_chain.h"

#include <optional>
#include <stdexcept>

#include "best_cycle.h"
#include "blade_steps.h"

namespace user_data {
    chain blade_chain(const attacker& weapon, const target_part& part, const int colour, const move_book& book, const double frames_of_wear) {
        const std::vector<move_edge> steps = blade_steps(weapon, part, colour, book);
        std::optional<std::vector<std::size_t>> circle = best_cycle(steps, frames_of_wear);
        if (!circle) {
            throw std::runtime_error("The game data has no chain of attacks for the weapon");
        }
        return chain_of(std::move(*circle), steps, book.moves_of(weapon.get_class()));
    }
} // user_data
