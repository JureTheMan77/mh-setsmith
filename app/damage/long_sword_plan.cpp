#include "long_sword_plan.h"

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "best_cycle.h"
#include "blade_steps.h"
#include "gauge_mix.h"

namespace user_data {
    namespace {
        constexpr double full_gauge = 100;
        constexpr double only_gauge = 1e4; // damage for a unit of the gauge

        // the quickest way to a full gauge, unless a slower one does more in the end; nothing when the blade does not reach the part often enough
        std::optional<chain> first_filling(const std::vector<move_edge>& steps, const std::vector<weapon_move>& moves, const double price, const double frames_of_wear) {
            for (const double worth : {price, only_gauge}) {
                if (std::optional<std::vector<std::size_t>> circle = best_cycle(steps, frames_of_wear, worth)) {
                    const chain found = chain_of(std::move(*circle), steps, moves);
                    if (found.get_gauge() > 0) {
                        return found.repeated(full_gauge / found.get_gauge());
                    }
                }
            }
            return std::nullopt;
        }

        // the spirit slashes need a gauge
        fight_plan plan_without_gauge(const std::vector<move_edge>& steps, const std::vector<weapon_move>& moves, const double frames_of_wear) {
            std::optional<std::vector<std::size_t>> circle = best_cycle(steps, frames_of_wear);
            if (!circle) {
                throw std::runtime_error("The game data has no chain of attacks for a long sword");
            }
            return fight_plan(chain_of(std::move(*circle), steps, moves));
        }
    }

    // The attack a full gauge gives lasts long enough to fill it again, so it never ends while the gauge stays level.
    fight_plan long_sword_plan(const attacker& weapon, const target_part& part, const int colour, const move_book& book, const double frames_of_wear) {
        const std::vector<weapon_move>& moves = book.moves_of(weapon.get_class());
        const attacker stronger = weapon.with_attack(weapon.get_attack() + static_cast<int>(book.get("spirit.attack")));
        const std::vector<move_edge> steps = blade_steps(stronger, part, colour, book, stance::spirited);
        const std::optional<gauge_mix> mix = best_mix(steps, frames_of_wear);
        const std::vector<move_edge> first_steps = blade_steps(weapon, part, colour, book, stance::filling);
        std::optional<chain> opening = mix ? first_filling(first_steps, moves, mix->get_price(), frames_of_wear) : std::nullopt;
        if (!opening) {
            return plan_without_gauge(first_steps, moves, frames_of_wear);
        }
        chain cycle = chain_of(mix->get_spending(), steps, moves);
        if (mix->get_filling()) {
            const chain filling = chain_of(*mix->get_filling(), steps, moves);
            cycle = filling.repeated(-cycle.get_gauge() / filling.get_gauge()).followed_by(cycle);
        }
        return fight_plan(std::move(cycle), std::move(opening));
    }
} // user_data
