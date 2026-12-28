#include "strongest_hit.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

#include "blade_bar.h"
#include "blade_steps.h"
#include "hit.h"

namespace user_data {
    namespace {
        constexpr double never = std::numeric_limits<double>::infinity();

        stance stance_of(const data_structures::weapon_class kind) {
            return kind == data_structures::weapon_class::long_sword ? stance::spirited : kind == data_structures::weapon_class::dual_blades ? stance::rested : stance::plain;
        }

        // from the idle stance over moves that hit nothing
        std::vector<double> frames_to_moves(const std::vector<move_edge>& steps, const std::vector<weapon_move>& moves) {
            std::vector<double> out(moves.size(), never);
            out.at(static_cast<std::size_t>(std::ranges::find(moves, std::string("idle"), &weapon_move::get_name) - moves.begin())) = 0;
            for (bool changed = true; changed;) {
                changed = false;
                for (const move_edge& step : steps) {
                    const double frames = out.at(step.get_from()) + step.get_frames();
                    if (step.get_damage().get_total() <= 0 && frames < out.at(step.get_to())) {
                        out.at(step.get_to()) = frames;
                        changed = true;
                    }
                }
            }
            return out;
        }
    }

    double gain_of(const strong_hit& one, const move_book& book, const double rate) {
        return one.raw * book.get("status.asleep") + one.other - rate * one.frames;
    }

    strong_hit strongest_hit(const attacker& weapon, const target_part& part, const move_book& book, const double rate) {
        const stance how = stance_of(weapon.get_class());
        const std::vector<weapon_move>& moves = book.moves_of(weapon.get_class());
        const int colour = blade_bar(*weapon.get_sharpness()).top_colour();
        const std::vector<move_edge> steps = blade_steps(weapon, part, colour, book, how);
        const std::vector<double> start = frames_to_moves(steps, moves);
        strong_hit best;
        for (const move_edge& step : steps) {
            const weapon_move& one = moves.at(step.get_from());
            const auto lands = [&](const move_hit& hit) { return hit.get_kind() == hit_kind::blade && part.is_reached_by(hit.get_top()); };
            const auto first = std::ranges::find_if(one.get_hits(), lands);
            if (first == one.get_hits().end() || step.get_damage().get_total() <= 0 || start.at(step.get_from()) == never) {
                continue;
            }
            const damage_split hit = hit_damage(weapon, part, swing_of(weapon, one, static_cast<std::size_t>(first - one.get_hits().begin()), book, how), colour, book);
            const strong_hit found = {hit.get_raw(), hit.get_other() + step.get_damage().get_total() - hit.get_total(), start.at(step.get_from()) + step.get_frames()};
            if (gain_of(found, book, rate) > gain_of(best, book, rate)) {
                best = found;
            }
        }
        return best;
    }
} // user_data
