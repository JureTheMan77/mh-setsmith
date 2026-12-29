#include "five_minutes.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <ranges>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "attack_answer.h"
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

        struct shot_fight {
            damage_result result;
            std::set<std::size_t> loads; // the ones that changed it

            [[nodiscard]] bool is_better_than(const shot_fight& other) const {
                const auto rate = [](const shot_fight& one) { return one.result.get_damage().get_total() / one.result.get_frames(); };
                return rate(*this) > rate(other) * (1 + 1e-9);
            }
        };

        shot_fight fight_with(const shooter& shots, const target& monster, const target_choice& choice, const move_book& book) {
            constexpr int quick_rounds = 6;
            constexpr double close_enough = 0.0005;
            const std::vector<aim_option>& options = choice.get_options();
            double time = fight_frames; // for the usual shots
            std::set<std::string> gone; // what builds up a status is not shot for its damage as well
            std::set<std::size_t> used;
            std::optional<shot_fight> last;
            // the time is above the first and not above the second, the quest is always enough
            const double quest = std::max<double>(monster.get_rank().get_quest_frames(), fight_frames);
            double too_short = 0;
            double enough = quest;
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
                double left = course.get_frames() * (1 - course.get_lost());
                const std::size_t before = gone.size();
                for (const course_share& one : course.get_shares()) {
                    if (one.load) {
                        left -= one.frames;
                        gone.insert(shots.loads.at(*one.load).name);
                        used.insert(*one.load);
                    }
                }
                if (gone.size() != before) {
                    too_short = 0;
                    enough = quest;
                }
                // planned for at least the time it takes, so nothing is shot that is not there
                else if (left <= time * (1 + close_enough)) {
                    enough = time;
                    last = shot_fight{mixed_fight(fights, course, shots.loads), {}};
                }
                else {
                    too_short = time;
                }
                const bool narrow = enough - too_short <= close_enough * enough;
                if (last && (narrow || (enough == time && left >= time * (1 - close_enough)))) {
                    last->loads = std::move(used);
                    return std::move(*last);
                }
                // the time it took is soon right, but not when it takes turns or hardly moves
                time = narrow ? enough : round < quick_rounds && left > too_short && left < enough ? left : (too_short + enough) / 2;
            }
        }

        shooter without_loads(const shooter& shots, const std::set<std::size_t>& dropped) {
            shooter out = shots;
            for (const std::size_t load : dropped | std::views::reverse) {
                const auto place = static_cast<std::ptrdiff_t>(load);
                out.stock.loads.erase(out.stock.loads.begin() + place);
                out.loads.erase(out.loads.begin() + place);
            }
            return out;
        }

        // Each used one alone, and all that build up the same as it: without one of them the next one takes its place.
        std::set<std::set<std::size_t>> droppable(const shooter& shots, const std::set<std::size_t>& used) {
            std::set<std::set<std::size_t>> out;
            for (const std::size_t load : used) {
                out.insert({load});
                std::set<std::size_t> same;
                for (std::size_t other = 0; other < shots.stock.loads.size(); other++) {
                    if (shots.stock.loads.at(other).kind == shots.stock.loads.at(load).kind) {
                        same.insert(other);
                    }
                }
                out.insert(std::move(same));
            }
            return out;
        }

        // Strong shots look worth a load for their damage alone, which the usual shots then miss. So every load has to prove itself in the whole fight.
        damage_result shot_minutes(const attacker& weapon, const target& monster, const move_book& book) {
            const target_choice choice(monster, shot_reaches(weapon, book), false, lost_times(weapon, monster, book));
            const std::vector<aim_option>& options = choice.get_options();
            if (options.empty() && monster.get_motion().empty()) {
                throw std::invalid_argument("a monster no shot hits");
            }
            shooter shots = weapon.get_class() == data_structures::weapon_class::bow ? bow_shots(weapon, monster, options, book) : bowgun_shots(weapon, monster, options, book);
            shot_fight best = fight_with(shots, monster, choice, book);
            for (bool better = true; better;) {
                better = false;
                const shooter all = shots;
                for (const std::set<std::size_t>& dropped : droppable(all, best.loads)) {
                    shooter fewer = without_loads(all, dropped);
                    if (shot_fight found = fight_with(fewer, monster, choice, book); found.is_better_than(best)) {
                        best = std::move(found);
                        shots = std::move(fewer);
                        better = true;
                    }
                }
            }
            return std::move(best.result);
        }
    }

    damage_result five_minutes(const attacker& weapon, const target& monster, const move_book& book) {
        const bool shoots = weapon.get_class() == data_structures::weapon_class::bow || data_structures::is_bowgun(weapon.get_class());
        return shoots ? shot_minutes(weapon, monster, book) : blade_minutes(weapon, monster, book);
    }
} // user_data
