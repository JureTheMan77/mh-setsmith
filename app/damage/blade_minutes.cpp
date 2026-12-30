#include "blade_minutes.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <utility>
#include <vector>

#include "attack_answer.h"
#include "blade_search.h"
#include "class_plan.h"
#include "fight_course.h"
#include "mixed_fight.h"
#include "strongest_hit.h"
#include "target_choice.h"

namespace user_data {
    namespace {
        constexpr double finest = 0.06; // the finest search adds at most so much

        // the fight on one target, searched only as far as somebody needs it
        class open_fight {
        private:
            blade_search search;
            option_rates most;
            std::optional<damage_result> found{};
            bool exact = false;

        public:
            open_fight(const attacker& weapon, const target& monster, const aim_option& option, const move_book& book, const int carried, const bool for_poison)
                : search(weapon, monster, option.part, book, option.low, carried, for_poison), most(search.most()) {
            }

            // no fight on the target does more
            [[nodiscard]] const option_rates& get_most() const {
                return most;
            }

            [[nodiscard]] const std::optional<damage_result>& get_found() const {
                return found;
            }

            // what it really does, as far as it is known
            [[nodiscard]] option_rates get_rates() const {
                return search.get_rates();
            }

            [[nodiscard]] bool is_exact() const {
                return exact;
            }

            void look() {
                found = search.found();
                const option_rates known = search.get_rates();
                const double times = std::min(1 / (1 - finest), known.get_damage() > 0 ? std::max(most.get_damage() / known.get_damage(), 1.0) : 1);
                most = known;
                most.raw *= times;
                most.other *= times;
                most.to_part *= times;
            }

            void look_closer() {
                found = search.found_exactly();
                most = search.get_rates();
                exact = true;
            }
        };

        // the fights on all the targets of a monster
        class open_fights {
        private:
            const attacker& weapon; // all three outlive this
            const target& monster;
            const move_book& book;
            int carried; // whetstones for five minutes
            bool for_poison;
            target_choice choice;
            std::vector<std::optional<open_fight>> fights;
            std::vector<option_rates> rates; // the most each could do

            void update(const std::size_t option) {
                rates.at(option) = fights.at(option)->get_most();
            }

            // the best part of a sleeping monster
            [[nodiscard]] strong_hit waking_hit(const std::vector<option_rates>& known) const {
                strong_hit out;
                if (!std::ranges::contains(weapon.get_attributes(), weapon_attribute::sleep, &attribute_value::get_kind)) {
                    return out;
                }
                const double rate = known.empty() ? 0 : std::ranges::max(known | std::views::transform(&option_rates::get_damage));
                for (const std::size_t option : choice.open_in(fight_phase::asleep)) {
                    const aim_option& one = choice.get_options().at(option);
                    const strong_hit hit = strongest_hit(weapon, monster.get_parts().at(one.part).raised_to(one.low), book, rate);
                    if (gain_of(hit, book, rate) > gain_of(out, book, rate)) {
                        out = hit;
                    }
                }
                return out;
            }

            [[nodiscard]] course_result fought(const std::vector<option_rates>& known) const {
                return fight_course(monster, choice, known, waking_hit(known), rules_of(book));
            }

            // one step closer to what the chosen ones really do, false when there is nothing left to see
            [[nodiscard]] bool look_closer() {
                std::vector<double> done(fights.size());
                for (const course_share& one : fought(rates).get_shares()) {
                    done.at(one.option) += one.frames * one.taken * (rates.at(one.option).raw * one.raised + rates.at(one.option).other);
                }
                bool settled = true;
                for (std::size_t option = 0; option < fights.size(); option++) {
                    if (done.at(option) <= 0) {
                        continue;
                    }
                    if (!fights.at(option)) {
                        fights.at(option).emplace(weapon, monster, choice.get_options().at(option), book, carried, for_poison);
                        update(option);
                        settled = false;
                    }
                    else if (!fights.at(option)->get_found()) {
                        fights.at(option)->look();
                        update(option);
                        settled = false;
                    }
                }
                // the finest search takes the longest, so it is only for the target that counts the most
                const auto main = static_cast<std::size_t>(std::ranges::max_element(done) - done.begin());
                if (settled && done.at(main) > 0 && !fights.at(main)->is_exact()) {
                    fights.at(main)->look_closer();
                    update(main);
                    settled = false;
                }
                return !settled;
            }

        public:
            // the shells of a gunlance go no higher than the lance
            open_fights(const attacker& weapon, const target& monster, const move_book& book, const int carried, const bool for_poison)
                : weapon(weapon), monster(monster), book(book), carried(carried), for_poison(for_poison), choice(monster, book.reaches_of(weapon.get_class()), true, lost_times(weapon, monster, book)), fights(choice.get_options().size()), rates(fights.size()) {
                // a part hardly ever takes more when it is higher: only a swing that misses is not held up
                const std::vector<aim_option>& options = choice.get_options();
                for (std::size_t option = 0; option < options.size(); option++) {
                    std::size_t low = option;
                    for (std::size_t other = 0; other < options.size(); other++) {
                        if (options.at(other).part == options.at(option).part && options.at(other).low < options.at(low).low) {
                            low = other;
                        }
                    }
                    if (!fights.at(low)) {
                        fights.at(low).emplace(weapon, monster, options.at(low), book, carried, for_poison);
                    }
                    rates.at(option) = fights.at(low)->get_most();
                }
            }

            [[nodiscard]] damage_result best() {
                while (!fights.empty() && look_closer()) {
                }
                std::vector<option_rates> done(fights.size());
                std::vector<std::pair<std::size_t, damage_result>> out;
                for (std::size_t option = 0; option < fights.size(); option++) {
                    if (fights.at(option) && fights.at(option)->get_found()) {
                        done.at(option) = fights.at(option)->get_rates();
                        out.emplace_back(option, *fights.at(option)->get_found());
                    }
                }
                return mixed_fight(out, fought(done));
            }
        };

        // the whole fight tells whether the chains that poison more are worth it
        damage_result best_with(const attacker& weapon, const target& monster, const move_book& book, const int carried) {
            damage_result out = open_fights(weapon, monster, book, carried, false).best();
            if (poison_of(weapon, monster)) {
                const auto rate = [](const damage_result& one) { return one.get_damage().get_total() / one.get_frames(); };
                if (damage_result other = open_fights(weapon, monster, book, carried, true).best(); rate(other) > rate(out)) {
                    out = std::move(other);
                }
            }
            return out;
        }
    }

    damage_result blade_minutes(const attacker& weapon, const target& monster, const move_book& book) {
        bool any = false;
        for (std::size_t part = 0; part < monster.get_parts().size(); part++) {
            any |= monster.get_aims().can_hit(part);
        }
        if (!any) {
            throw std::invalid_argument("a monster without parts");
        }
        // a longer fight takes more whetstones than the five minutes the attacks are looked for in
        const int all = static_cast<int>(book.get("whetstone.carried"));
        damage_result out = best_with(weapon, monster, book, all);
        for (int carried = all; out.get_sharpenings() > all && carried > 0;) {
            carried = std::min(carried - 1, static_cast<int>(std::ceil(all * fight_frames / out.get_frames())));
            out = best_with(weapon, monster, book, carried);
        }
        return out;
    }
} // user_data
