#include "blade_steps.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "blade_wear.h"
#include "hit.h"
#include "move_edge.h"
#include "swing.h"
#include "stamina.h"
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
            int spirit = 0;
            int hits = 0;
            int stun = 0;
        };

        double frozen_frames(const int freeze, const double effect, const move_book& book) {
            if (effect >= full_effect) {
                return units_in_frame * freeze;
            }
            return effect >= book.get("hit.good") ? slowed * freeze : 0;
        }

        // charging counts faster with Focus
        double frames_of_charge(const attacker& weapon, const int charge, const move_book& book) {
            const double speed = weapon.has(threshold_ids::focus) ? book.get("focus.charge") : weapon.has(threshold_ids::distracted) ? book.get("distracted.charge") : 1;
            return std::ceil(charge / speed - 1e-6);
        }

        // whole numbers all the way, as the game does it
        int scaled(const int amount, const double times) {
            return static_cast<int>(static_cast<float>(amount) * static_cast<float>(times));
        }

        double spirit_skill(const attacker& weapon, const move_book& book) {
            return weapon.has(threshold_ids::focus) ? book.get("spirit.focus") : weapon.has(threshold_ids::distracted) ? book.get("spirit.distracted") : 1;
        }

        // what a hit adds to the spirit gauge
        int spirit_of(const attacker& weapon, const int spirit, const double effect, const move_book& book) {
            const double landed = book.get(effect >= full_effect ? "spirit.gain_good" : effect >= book.get("hit.good") ? "spirit.gain" : "spirit.gain_weak");
            return scaled(scaled(spirit, landed), spirit_skill(weapon, book));
        }

        int stamina_of_dodge(const attacker& weapon, const move_book& book) {
            const int full = static_cast<int>(book.get("stamina.dodge"));
            if (weapon.has(threshold_ids::constitution_2)) {
                return full >> 1;
            }
            if (weapon.has(threshold_ids::constitution_1)) {
                return full - (full >> 2);
            }
            if (weapon.has(threshold_ids::constitution_minus_1)) {
                return scaled(full, book.get("stamina.constitution_1"));
            }
            return weapon.has(threshold_ids::constitution_minus_2) ? scaled(full, book.get("stamina.constitution_2")) : full;
        }

        double gauge_of(const attacker& weapon, const weapon_move& one, const so_far& done, const double frames, const move_book& book, const stance how) {
            const bool dodge = one.get_name() == "dodge";
            switch (how) {
                case stance::rested:
                    return dodge ? stamina_of_dodge(weapon, book) : frames * book.get("stamina.back");
                case stance::demon:
                    return frames * drained_stamina(weapon, book.get("stamina.demon_mode"), book) + (dodge ? stamina_of_dodge(weapon, book) : 0);
                case stance::spirited:
                    return done.spirit - scaled(one.get_spirit(), spirit_skill(weapon, book));
                case stance::filling:
                    return done.spirit - frames / book.get("spirit.drain_frames");
                case stance::plain:
                    break;
            }
            return 0;
        }

        // whether the move can follow, one of the spirit moves without a gauge never pays off once the gauge is full
        bool follows(const move_next& next, const weapon_move& to, const stance how) {
            constexpr int full_gauge = 100;
            if (to.get_name() == "sharpen") {
                return false; // no attack, whetstone_stop.h counts it
            }
            if (to.get_name() == "demon_dance") {
                return how == stance::demon;
            }
            if (how == stance::spirited) {
                return next.get_spirit_to() == full_gauge;
            }
            return how != stance::filling || (next.get_spirit_from() == 0 && next.get_spirit_to() == full_gauge);
        }

        // begun with the weapon on the back, 0x09AA0F60 marks the attacks of every class
        bool is_drawn(const weapon_move& one) {
            return one.get_name() == "draw" || one.get_name().ends_with("_drawn");
        }

        std::size_t place_of(const std::vector<weapon_move>& moves, const std::string& name) {
            const auto found = std::ranges::find(moves, name, &weapon_move::get_name);
            if (found == moves.end()) {
                throw std::out_of_range("The game data has no move " + name);
            }
            return static_cast<std::size_t>(found - moves.begin());
        }

        void add_steps(std::vector<move_edge>& steps, const std::size_t from, const attacker& weapon, const target_part& part, const int colour, const move_book& book, const stance how) {
            const std::vector<weapon_move>& moves = book.moves_of(weapon.get_class());
            const weapon_move& one = moves.at(from);
            std::vector<so_far> after; // after every hit
            so_far sum;
            std::optional<int> landed_at;
            for (std::size_t index = 0; index < one.get_hits().size(); index++) {
                const move_hit& hit = one.get_hits().at(index);
                // a swing below the part only takes its time
                if (hit.get_kind() != hit_kind::blade || !part.is_reached_by(hit.get_top())) {
                    after.push_back(sum);
                    continue;
                }
                const swing blow = swing_of(weapon, one, index, book, how);
                const double effect = effect_of(weapon, part, blow, colour, book);
                sum.damage.add(hit_damage(weapon, part, blow, colour, book));
                sum.wear += wear_of_hit(weapon, effect, book);
                sum.hits++;
                sum.stun += hit.get_stun() * part.get_stun() / 100;
                sum.spirit += spirit_of(weapon, hit.get_spirit(), effect, book);
                if (one.can_bounce() && bounces(weapon, effect, book)) {
                    const double frames = hit.get_at() / units_in_frame + sum.frames;
                    steps.emplace_back(from, place_of(moves, "bounce"), frames, sum.damage, sum.wear, gauge_of(weapon, one, sum, frames, book, how), sum.hits, sum.stun);
                    return;
                }
                // two hits at once hold the animation once
                if (landed_at != hit.get_at()) {
                    sum.frames += frozen_frames(hit.get_freeze(), effect, book);
                }
                landed_at = hit.get_at();
                after.push_back(sum);
            }
            for (const move_next& next : one.get_next()) {
                if (!follows(next, moves.at(next.get_to()), how)) {
                    continue;
                }
                const auto landed = std::ranges::count_if(one.get_hits(), [&](const move_hit& hit) { return hit.get_at() < next.get_at(); });
                const so_far done = landed > 0 ? after.at(static_cast<std::size_t>(landed) - 1) : so_far{};
                const double frames = next.get_at() / units_in_frame + frames_of_charge(weapon, next.get_charge(), book) + done.frames;
                steps.emplace_back(from, next.get_to(), frames, done.damage, done.wear, gauge_of(weapon, one, done, frames, book, how), done.hits, done.stun);
            }
        }

        // the chain begins at the idle stance, else after the dodge, the hop or the bounce
        std::size_t start_of(const std::vector<std::size_t>& circle, const std::vector<move_edge>& steps, const std::vector<weapon_move>& moves) {
            for (const std::string name : {"idle", "dodge", "hop", "bounce"}) {
                const auto found = std::ranges::find_if(circle, [&](const std::size_t step) { return moves.at(steps.at(step).get_from() % moves.size()).get_name() == name; });
                if (found != circle.end()) {
                    return (static_cast<std::size_t>(found - circle.begin()) + 1) % circle.size();
                }
            }
            return 0;
        }
    }

    swing swing_of(const attacker& weapon, const weapon_move& one, const std::size_t index, const move_book& book, const stance how) {
        const move_hit& hit = one.get_hits().at(index);
        const bool drawn = weapon.has(threshold_ids::art_of_unsheathing) && is_drawn(one);
        const int factor = how == stance::spirited ? hit.get_factor() * static_cast<int>(book.get("spirit.boost")) / 100 : hit.get_factor();
        // the element of dual blades is cut, in the demon dance all but the first hit twice
        const int cuts = weapon.get_class() != data_structures::weapon_class::dual_blades ? 0 : one.get_name() == "demon_dance" && index > 0 ? 2 : 1;
        return swing(hit.get_power(), factor, how == stance::demon ? book.get("demon_mode.power") : 1, cuts, drawn, hit.is_well_timed());
    }

    std::vector<move_edge> blade_steps(const attacker& weapon, const target_part& part, const int colour, const move_book& book, const stance how) {
        std::vector<move_edge> steps;
        for (std::size_t from = 0; from < book.moves_of(weapon.get_class()).size(); from++) {
            add_steps(steps, from, weapon, part, colour, book, how);
        }
        return steps;
    }

    chain chain_of(std::vector<std::size_t> circle, const std::vector<move_edge>& steps, const std::vector<weapon_move>& moves) {
        std::ranges::rotate(circle, circle.begin() + static_cast<std::ptrdiff_t>(start_of(circle, steps, moves)));
        std::vector<std::string> labels;
        double frames = 0;
        double wear = 0;
        double gauge = 0;
        double hits = 0;
        double stun = 0;
        damage_split damage;
        bool bouncing = false;
        for (const std::size_t index : circle) {
            const move_edge& step = steps.at(index);
            const weapon_move& one = moves.at(step.get_from() % moves.size());
            if (!one.get_label().empty()) {
                labels.push_back(one.get_label());
            }
            bouncing = bouncing || one.get_name() == "bounce";
            frames += step.get_frames();
            wear += step.get_wear();
            gauge += step.get_gauge();
            hits += step.get_hits();
            stun += step.get_stun();
            damage.add(step.get_damage());
        }
        return {std::move(labels), frames, damage, wear, gauge, bouncing, hits, stun};
    }
} // user_data
