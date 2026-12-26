#include "blade_chain.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "best_cycle.h"
#include "hit.h"
#include "move_edge.h"
#include "swing.h"
#include "threshold_ids.h"

namespace user_data {
    namespace {
        constexpr double units_in_frame = 2;
        constexpr double slowed = 0.9; // of the frames of a middling hit, the animation goes on at a tenth of its speed
        constexpr double full_effect = 1;

        // what has happened in a move by some moment
        struct so_far {
            double frames = 0; // the animation stood
            damage_split damage{};
            double wear = 0;
        };

        double frozen_frames(const int freeze, const double effect, const move_book& book) {
            if (effect >= full_effect) {
                return units_in_frame * freeze;
            }
            return effect >= book.get("hit.good") ? slowed * freeze : 0;
        }

        // Sharp Sword spares every other hit, but not on a part too hard for the blade
        double wear_of(const attacker& weapon, const double effect, const move_book& book) {
            if (effect <= book.get("hit.bounce")) {
                return std::abs(book.get("sharpness.bounce"));
            }
            return std::abs(book.get("sharpness.hit")) * (weapon.has(threshold_ids::sharp_sword) ? 0.5 : 1);
        }

        // charging counts faster with Focus
        double frames_of_charge(const attacker& weapon, const int charge, const move_book& book) {
            const double speed = weapon.has(threshold_ids::focus) ? book.get("focus.charge") : weapon.has(threshold_ids::distracted) ? book.get("distracted.charge") : 1;
            return std::ceil(charge / speed - 1e-6);
        }

        std::size_t place_of(const std::vector<weapon_move>& moves, const std::string& name) {
            const auto found = std::ranges::find(moves, name, &weapon_move::get_name);
            if (found == moves.end()) {
                throw std::out_of_range("The game data has no move " + name);
            }
            return static_cast<std::size_t>(found - moves.begin());
        }

        void add_steps(std::vector<move_edge>& steps, const std::size_t from, const attacker& weapon, const target_part& part, const int colour, const move_book& book) {
            const std::vector<weapon_move>& moves = book.moves_of(weapon.get_class());
            const weapon_move& one = moves.at(from);
            const bool drawn = weapon.has(threshold_ids::art_of_unsheathing) && one.get_name().ends_with("_drawn");
            std::vector<so_far> after; // after every hit
            so_far sum;
            for (std::size_t index = 0; index < one.get_hits().size(); index++) {
                const move_hit& hit = one.get_hits().at(index);
                if (hit.get_kind() != hit_kind::blade) {
                    after.push_back(sum);
                    continue;
                }
                const swing blow(hit.get_power(), hit.get_factor(), 1, 0, drawn);
                const double effect = effect_of(weapon, part, blow, colour, book);
                sum.damage.add(hit_damage(weapon, part, blow, colour, book));
                sum.wear += wear_of(weapon, effect, book);
                if (one.can_bounce() && bounces(weapon, effect, book)) {
                    steps.emplace_back(from, place_of(moves, "bounce"), hit.get_at() / units_in_frame + sum.frames, sum.damage, sum.wear);
                    return;
                }
                // two hits at once hold the animation once
                if (index == 0 || one.get_hits().at(index - 1).get_at() != hit.get_at()) {
                    sum.frames += frozen_frames(hit.get_freeze(), effect, book);
                }
                after.push_back(sum);
            }
            for (const move_next& next : one.get_next()) {
                const auto landed = std::ranges::count_if(one.get_hits(), [&](const move_hit& hit) { return hit.get_at() < next.get_at(); });
                const so_far done = landed > 0 ? after.at(static_cast<std::size_t>(landed) - 1) : so_far{};
                steps.emplace_back(from, next.get_to(), next.get_at() / units_in_frame + frames_of_charge(weapon, next.get_charge(), book) + done.frames, done.damage, done.wear);
            }
        }

        // the chain begins at the idle stance, else after the dodge, the hop or the bounce
        std::size_t start_of(const std::vector<std::size_t>& circle, const std::vector<move_edge>& steps, const std::vector<weapon_move>& moves) {
            for (const std::string name : {"idle", "dodge", "hop", "bounce"}) {
                const auto found = std::ranges::find_if(circle, [&](const std::size_t step) { return moves.at(steps.at(step).get_from()).get_name() == name; });
                if (found != circle.end()) {
                    return (static_cast<std::size_t>(found - circle.begin()) + 1) % circle.size();
                }
            }
            return 0;
        }
    }

    chain blade_chain(const attacker& weapon, const target_part& part, const int colour, const move_book& book, const double frames_of_wear) {
        const std::vector<weapon_move>& moves = book.moves_of(weapon.get_class());
        std::vector<move_edge> steps;
        for (std::size_t from = 0; from < moves.size(); from++) {
            add_steps(steps, from, weapon, part, colour, book);
        }
        std::optional<std::vector<std::size_t>> circle = best_cycle(steps, frames_of_wear);
        if (!circle) {
            throw std::runtime_error("The game data has no chain of attacks for the weapon");
        }
        std::ranges::rotate(*circle, circle->begin() + static_cast<std::ptrdiff_t>(start_of(*circle, steps, moves)));
        std::vector<std::string> labels;
        double frames = 0;
        double wear = 0;
        damage_split damage;
        bool bouncing = false;
        for (const std::size_t index : *circle) {
            const move_edge& step = steps.at(index);
            const weapon_move& one = moves.at(step.get_from());
            if (!one.get_label().empty()) {
                labels.push_back(one.get_label());
            }
            bouncing = bouncing || one.get_name() == "bounce";
            frames += step.get_frames();
            wear += step.get_wear();
            damage.add(step.get_damage());
        }
        return {std::move(labels), frames, damage, wear, bouncing};
    }
} // user_data
