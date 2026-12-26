#include "dual_blades_plan.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "blade_steps.h"
#include "gauge_mix.h"

namespace user_data {
    namespace {
        gauge_mix mix_of(const std::vector<move_edge>& steps, const double frames_of_wear) {
            const std::optional<gauge_mix> out = best_mix(steps, frames_of_wear);
            if (!out) {
                throw std::runtime_error("The game data has no chain of attacks for dual blades");
            }
            return *out;
        }

        // both chains, so that the stamina stays
        chain level_chain(const gauge_mix& mix, const std::vector<move_edge>& steps, const std::vector<weapon_move>& moves) {
            const chain spending = chain_of(mix.get_spending(), steps, moves);
            if (!mix.get_filling()) {
                return spending;
            }
            const chain filling = chain_of(*mix.get_filling(), steps, moves);
            return spending.followed_by(filling.repeated(-spending.get_gauge() / filling.get_gauge()));
        }

        // the demon mode starts from the idle stance, so the dodge before it takes to its end instead of going on with a slash
        double frames_to_stance(const std::vector<weapon_move>& moves) {
            constexpr double units_in_frame = 2;
            const auto dodge = std::ranges::find(moves, std::string("dodge"), &weapon_move::get_name);
            if (dodge == moves.end() || dodge->get_next().empty()) {
                return 0;
            }
            const auto [first, last] = std::ranges::minmax(dodge->get_next(), {}, &move_next::get_at);
            return (last.get_at() - first.get_at()) / units_in_frame;
        }
    }

    fight_plan dual_blades_plan(const attacker& weapon, const target_part& part, const int colour, const move_book& book, const double frames_of_wear) {
        const std::vector<weapon_move>& moves = book.moves_of(weapon.get_class());
        std::vector<move_edge> steps = blade_steps(weapon, part, colour, book, stance::rested);
        const chain rested = level_chain(mix_of(steps, frames_of_wear), steps, moves);
        const std::vector<move_edge> demon = blade_steps(weapon, part, colour, book, stance::demon);
        for (const move_edge& step : demon) {
            steps.emplace_back(step.get_from() + moves.size(), step.get_to() + moves.size(), step.get_frames(), step.get_damage(), step.get_wear(), step.get_gauge(), step.get_hits());
        }
        const gauge_mix mix = mix_of(steps, frames_of_wear);
        if (!mix.get_filling() || steps.at(mix.get_spending().front()).get_from() < moves.size()) {
            return fight_plan(rested);
        }
        const auto turning_on = std::ranges::find_if(demon, [&](const move_edge& step) { return moves.at(step.get_from()).get_name() == "demon_mode"; });
        if (turning_on == demon.end()) {
            throw std::runtime_error("The game data has no demon mode");
        }
        const chain on = chain_of({static_cast<std::size_t>(turning_on - demon.begin())}, demon, moves);
        const chain fast = chain_of(mix.get_spending(), steps, moves);
        const chain slow = chain_of(*mix.get_filling(), steps, moves);
        const double full = book.get("stamina.full");
        const chain stance({}, frames_to_stance(moves), {}, 0, 0, false);
        const chain once = on.followed_by(fast.repeated((full + on.get_gauge()) / -fast.get_gauge()));
        const chain both = once.followed_by(slow.repeated(full / slow.get_gauge())).followed_by(stance);
        return both.get_rate(frames_of_wear) > rested.get_rate(frames_of_wear) ? fight_plan(both, once) : fight_plan(rested);
    }
} // user_data
