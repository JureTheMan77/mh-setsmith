#include "five_minutes.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <ranges>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "blade_minutes.h"
#include "bow_shots.h"
#include "bowgun_shots.h"
#include "class_plan.h"
#include "fight_course.h"
#include "mixed_fight.h"
#include "shot_reach.h"
#include "strongest_hit.h"
#include "target_choice.h"

namespace user_data {
    namespace {
        // the best shot at a sleeping monster
        strong_hit waking_shot(const shooter& shots, const target_choice& choice, const std::vector<option_rates>& rates, const move_book& book) {
            const double rate = rates.empty() ? 0 : std::ranges::max(rates | std::views::transform(&option_rates::get_damage));
            strong_hit out;
            for (const std::size_t option : choice.open_in(fight_phase::asleep)) {
                for (const strong_hit& one : shots.strong.at(option)) {
                    if (gain_of(one, book, rate) > gain_of(out, book, rate)) {
                        out = one;
                    }
                }
            }
            return out;
        }

        damage_result shot_minutes(const attacker& weapon, const target& monster, const move_book& book) {
            constexpr int most_rounds = 5;
            constexpr double close_enough = 0.01;
            const target_choice choice(monster, shot_reaches(weapon, book), false);
            const std::vector<aim_option>& options = choice.get_options();
            if (options.empty() && monster.get_motion().empty()) {
                throw std::invalid_argument("a monster no shot hits");
            }
            const shooter shots = weapon.get_class() == data_structures::weapon_class::bow ? bow_shots(weapon, monster, options, book) : bowgun_shots(weapon, monster, options, book);
            double time = fight_frames; // for the usual shots
            std::set<std::string> gone; // what builds up a status is not shot for its damage as well
            for (int round = 1;; round++) {
                std::vector<std::pair<std::size_t, damage_result>> fights;
                std::vector<option_rates> rates(options.size());
                for (std::size_t option = 0; option < options.size(); option++) {
                    if (std::optional<damage_result> found = shots.usual(option, time, gone)) {
                        const damage_split& damage = found->get_damage();
                        rates.at(option) = {damage.get_raw() / time, damage.get_other() / time, damage.get_total() / time};
                        fights.emplace_back(option, std::move(*found));
                    }
                }
                const course_result course = fight_course(monster, choice, rates, waking_shot(shots, choice, rates, book), rules_of(book), shots.stock);
                // the limited shots last for less of a longer fight
                double left = course.get_frames();
                const std::size_t before = gone.size();
                for (const course_share& one : course.get_shares()) {
                    if (one.load) {
                        left -= one.frames;
                        gone.insert(shots.loads.at(*one.load).name);
                    }
                }
                if (round == most_rounds || (gone.size() == before && std::abs(left - time) <= close_enough * time)) {
                    return mixed_fight(fights, course, shots.loads);
                }
                time = std::max(left, 1.0);
            }
        }
    }

    damage_result five_minutes(const attacker& weapon, const target& monster, const move_book& book) {
        const bool shoots = weapon.get_class() == data_structures::weapon_class::bow || data_structures::is_bowgun(weapon.get_class());
        return shoots ? shot_minutes(weapon, monster, book) : blade_minutes(weapon, monster, book);
    }
} // user_data
