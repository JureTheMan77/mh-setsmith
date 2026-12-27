#include "dual_blades_plan.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "blade_steps.h"
#include "gauge_mix.h"
#include "named_moves.h"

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

        // the demon mode starts from the idle stance, so one move of the chain before it takes to its end instead of going on with the next one
        double frames_to_stance(const std::vector<std::size_t>& chain, const std::vector<move_edge>& steps, const std::vector<weapon_move>& moves) {
            std::optional<double> least;
            for (const std::size_t place : chain) {
                const std::vector<move_next>& next = moves.at(steps.at(place).get_from()).get_next();
                const auto idle = std::ranges::find_if(next, [&](const move_next& one) { return moves.at(one.get_to()).get_name() == "idle"; });
                const auto going_on = std::ranges::find(next, steps.at(place).get_to(), &move_next::get_to);
                if (idle != next.end() && going_on != next.end()) {
                    const double frames = (idle->get_at() - going_on->get_at()) / units_in_frame;
                    least = std::min(least.value_or(frames), frames);
                }
            }
            return least.value_or(0);
        }
    }

    fight_plan dual_blades_plan(const attacker& weapon, const target_part& part, const int colour, const move_book& book, const double frames_of_wear) {
        const std::vector<weapon_move>& moves = book.moves_of(weapon.get_class());
        const std::vector<move_edge> normal = blade_steps(weapon, part, colour, book, stance::rested);
        const std::vector<move_edge> demon = blade_steps(weapon, part, colour, book, stance::demon);
        const auto is_from = [&](const move_edge& step, const std::string_view name) { return moves.at(step.get_from()).get_name() == name; };
        const auto turning_on = std::ranges::find_if(demon, [&](const move_edge& step) { return is_from(step, "demon_mode"); });
        if (turning_on == demon.end()) {
            throw std::runtime_error("The game data has no demon mode");
        }
        const chain on = chain_of({static_cast<std::size_t>(turning_on - demon.begin())}, demon, moves);
        const double full = book.get("stamina.full");

        // in demon mode until the stamina is gone, with a last dance or without one, then back to all of it
        const auto with_demon_mode = [&](const std::optional<chain>& dance) -> std::optional<fight_plan> {
            std::vector<move_edge> steps = normal;
            for (const move_edge& step : demon) {
                if (!dance || (!is_from(step, "demon_dance") && moves.at(step.get_to()).get_name() != "demon_dance")) {
                    steps.emplace_back(step.get_from() + moves.size(), step.get_to() + moves.size(), step.get_frames(), step.get_damage(), step.get_wear(), step.get_gauge(), step.get_hits());
                }
            }
            const gauge_mix mix = mix_of(steps, frames_of_wear);
            if (!mix.get_filling() || steps.at(mix.get_spending().front()).get_from() < moves.size()) {
                return std::nullopt;
            }
            const chain fast = chain_of(mix.get_spending(), steps, moves);
            const chain slow = chain_of(*mix.get_filling(), steps, moves);
            const double left = full + on.get_gauge() + (dance ? dance->get_gauge() : 0);
            chain once = on.followed_by(fast.repeated(left / -fast.get_gauge()));
            if (dance) {
                once = once.followed_by(*dance);
            }
            // the stamina comes back in that time too
            const double waiting = frames_to_stance(*mix.get_filling(), steps, moves);
            const chain stance({}, waiting, {}, 0, waiting * book.get("stamina.back"), false);
            return fight_plan(once.followed_by(slow.repeated((full - stance.get_gauge()) / slow.get_gauge())).followed_by(stance), once);
        };

        fight_plan best(level_chain(mix_of(normal, frames_of_wear), normal, moves));
        std::vector<std::optional<chain>> last = {std::nullopt};
        const auto dancing = std::ranges::find_if(demon, [&](const move_edge& step) { return is_from(step, "demon_dance") && moves.at(step.get_to()).get_name() == "idle"; });
        if (dancing != demon.end()) {
            last.emplace_back(chain_of({static_cast<std::size_t>(dancing - demon.begin())}, demon, moves));
        }
        for (const std::optional<chain>& dance : last) {
            const std::optional<fight_plan> other = with_demon_mode(dance);
            if (other && other->get_cycle().get_rate(frames_of_wear) > best.get_cycle().get_rate(frames_of_wear)) {
                best = *other;
            }
        }
        return best;
    }
} // user_data
