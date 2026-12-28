#include "blade_minutes.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "blade_search.h"
#include "class_plan.h"
#include "mixed_fight.h"
#include "target_choice.h"

namespace user_data {
    namespace {
        // the fight on one target, searched only as far as somebody needs it
        class open_fight {
        private:
            static constexpr double finest = 0.06; // the finest search adds at most so much

            blade_search search;
            double most;
            std::optional<damage_result> found{};
            bool exact = false;

        public:
            open_fight(const attacker& weapon, const target& monster, const aim_option& option, const move_book& book) : search(weapon, monster, option.part, book, option.low), most(search.most()) {
            }

            // no fight on the target does more
            [[nodiscard]] double get_most() const {
                return most;
            }

            // how much of it counts against the health of the part, all as long as nobody knows
            [[nodiscard]] double get_to_part() const {
                return found && found->get_damage().get_total() > 0 ? most * (1 - found->get_damage().get(damage_source::poison) / found->get_damage().get_total()) : most;
            }

            [[nodiscard]] const std::optional<damage_result>& get_found() const {
                return found;
            }

            [[nodiscard]] bool is_exact() const {
                return exact;
            }

            void look() {
                found = search.found();
                most = std::min(most, found->get_damage().get_total() / (1 - finest));
            }

            void look_closer() {
                found = search.found_exactly();
                most = found->get_damage().get_total();
                exact = true;
            }
        };

        // the fights on all the targets of a monster
        class open_fights {
        private:
            const attacker& weapon; // all three outlive this
            const target& monster;
            const move_book& book;
            target_choice choice;
            std::vector<std::optional<open_fight>> fights;
            std::vector<double> rates; // the most each could do
            std::vector<double> to_parts;

            void open(const std::size_t option) {
                fights.at(option).emplace(weapon, monster, choice.get_options().at(option), book);
                update(option);
            }

            void update(const std::size_t option) {
                rates.at(option) = fights.at(option)->get_most() / fight_frames;
                to_parts.at(option) = fights.at(option)->get_to_part() / fight_frames;
            }

            // one step closer to what the chosen ones really do, false when there is nothing left to see
            [[nodiscard]] bool look_closer() {
                const chosen_shares chosen = choice.best(rates, to_parts);
                const std::vector<double>& shares = chosen.get_shares();
                bool settled = true;
                std::size_t main = 0;
                for (std::size_t option = 0; option < fights.size(); option++) {
                    if (shares.at(option) <= 0) {
                        continue;
                    }
                    if (shares.at(option) * rates.at(option) > shares.at(main) * rates.at(main)) {
                        main = option;
                    }
                    if (!fights.at(option)) {
                        open(option);
                        settled = false;
                    }
                    else if (!fights.at(option)->get_found()) {
                        fights.at(option)->look();
                        update(option);
                        settled = false;
                    }
                }
                // the finest search takes the longest, so it is only for the target that counts the most
                if (settled && shares.at(main) > 0 && !fights.at(main)->is_exact()) {
                    fights.at(main)->look_closer();
                    update(main);
                    settled = false;
                }
                return !settled;
            }

        public:
            // the shells of a gunlance go no higher than the lance
            open_fights(const attacker& weapon, const target& monster, const move_book& book)
                : weapon(weapon), monster(monster), book(book), choice(monster, book.reaches_of(weapon.get_class()), true), fights(choice.get_options().size()), rates(fights.size()), to_parts(fights.size()) {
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
                        fights.at(low).emplace(weapon, monster, options.at(low), book);
                    }
                    rates.at(option) = fights.at(low)->get_most() / fight_frames;
                    to_parts.at(option) = rates.at(option);
                }
            }

            [[nodiscard]] damage_result best() {
                if (fights.empty()) {
                    return mixed_fight({});
                }
                while (look_closer()) {
                }
                std::vector<double> done;
                std::vector<double> done_to_parts;
                for (const std::optional<open_fight>& one : fights) {
                    const damage_split damage = one && one->get_found() ? one->get_found()->get_damage() : damage_split();
                    done.push_back(damage.get_total() / fight_frames);
                    done_to_parts.push_back((damage.get_total() - damage.get(damage_source::poison)) / fight_frames);
                }
                const chosen_shares shares = choice.best(done, done_to_parts);
                std::vector<std::pair<double, damage_result>> out;
                for (std::size_t option = 0; option < fights.size(); option++) {
                    if (done.at(option) > 0) {
                        out.emplace_back(shares.get_shares().at(option), *fights.at(option)->get_found());
                    }
                }
                return mixed_fight(out, monster.get_rank().get_damage());
            }
        };
    }

    damage_result blade_minutes(const attacker& weapon, const target& monster, const move_book& book) {
        bool any = false;
        for (std::size_t part = 0; part < monster.get_parts().size(); part++) {
            any |= monster.get_aims().can_hit(part);
        }
        if (!any) {
            throw std::invalid_argument("a monster without parts");
        }
        return open_fights(weapon, monster, book).best();
    }
} // user_data
