#include "five_minutes.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "class_plan.h"
#include "threshold_ids.h"

namespace user_data {
    namespace {
        constexpr double units_in_frame = 2;
        constexpr int red = 0;

        double frames_of_sharpening(const attacker& weapon, const move_book& book) {
            const double skipped = weapon.has(threshold_ids::fast_sharpening) ? book.get("sharpen.skip_to") - book.get("sharpen.skip_from") : 0;
            return (book.get("sharpen.length") - skipped) / units_in_frame;
        }

        // the bar of the blade, 0 red to 6 purple
        class blade_bar {
        private:
            std::array<int, 7> bounds;
            int length;

        public:
            explicit blade_bar(const weapon_sharpness& sharpness) : bounds(sharpness.get_bounds()), length(weapon_sharpness::length_at(sharpness.get_level())) {
            }

            [[nodiscard]] int top_colour() const {
                const auto found = std::ranges::find_if(bounds, [&](const int bound) { return bound >= length; });
                return found != bounds.end() ? static_cast<int>(found - bounds.begin()) : static_cast<int>(bounds.size()) - 1;
            }

            // how much of the bar is left when the colour is used up
            [[nodiscard]] int end_of(const int colour) const {
                return colour > 0 ? std::min(bounds.at(static_cast<std::size_t>(colour) - 1), length) : 0;
            }

            [[nodiscard]] int length_of(const int colour) const {
                return std::min(bounds.at(static_cast<std::size_t>(colour)), length) - end_of(colour);
            }
        };

        // the fight on one part
        class blade_fight {
        private:
            const attacker& weapon;
            const target_part& part;
            const move_book& book;
            blade_bar bar;
            int top;
            double sharpening;
            double restored; // of the best colour by a whetstone
            std::map<int, fight_plan> plans;
            damage_split damage;
            double left = fight_frames;
            int sharpenings = 0;

            // the best colour pays for its sharpening, red is never sharpened
            const fight_plan& plan_of(const int colour) {
                const auto found = plans.find(colour);
                if (found != plans.end()) {
                    return found->second;
                }
                const double frames_of_wear = colour == top && top > red ? sharpening / restored : 0;
                return plans.emplace(colour, class_plan(weapon, part, colour, book, frames_of_wear)).first->second;
            }

            // attacks until so much of the bar is gone or the time is up
            void attack(const int colour, const double wear) {
                const chain& one = plan_of(colour).get_cycle();
                const double times = std::min(left / one.get_frames(), one.get_wear() > 0 && colour > red ? wear / one.get_wear() : left / one.get_frames());
                damage.add(one.get_damage(), times);
                left -= times * one.get_frames();
            }

            [[nodiscard]] double rate_of(const int colour) {
                return plan_of(colour).get_cycle().get_rate();
            }

            // the last whetstone has to pay off before the time is up
            [[nodiscard]] bool worth_sharpening() {
                return top > red && left > sharpening && (left - sharpening) * rate_of(top) > left * rate_of(next_below(top));
            }

            // some blades skip a colour
            [[nodiscard]] int next_below(const int colour) const {
                int out = colour - 1;
                while (out > red && bar.length_of(out) <= 0) {
                    out--;
                }
                return std::max(out, red);
            }

        public:
            blade_fight(const attacker& weapon, const target_part& part, const move_book& book)
                : weapon(weapon), part(part), book(book), bar(*weapon.get_sharpness()), top(bar.top_colour()), sharpening(frames_of_sharpening(weapon, book)),
                  restored(std::min<double>(bar.length_of(top), book.get("sharpen.restored"))) {
            }

            [[nodiscard]] damage_split run() {
                double worn = 0;
                if (const std::optional<chain>& opening = plan_of(top).get_opening()) {
                    damage.add(opening->get_damage());
                    left -= opening->get_frames();
                    worn = opening->get_wear();
                }
                attack(top, std::max(0.0, bar.length_of(top) - worn));
                while (left > 0 && worth_sharpening()) {
                    left -= sharpening;
                    sharpenings++;
                    attack(top, restored);
                }
                for (int colour = top; left > 1e-6 && colour > red;) {
                    colour = next_below(colour);
                    attack(colour, bar.length_of(colour));
                }
                return damage;
            }

            [[nodiscard]] int get_sharpenings() const {
                return sharpenings;
            }

            [[nodiscard]] const chain& best_chain() {
                return plan_of(top).get_cycle();
            }
        };
    }

    damage_result five_minutes(const attacker& weapon, const target& monster, const move_book& book) {
        if (!weapon.get_sharpness()) {
            throw std::invalid_argument("not a blade");
        }
        std::optional<damage_result> best;
        for (std::size_t index = 0; index < monster.get_parts().size(); index++) {
            blade_fight fight(weapon, monster.get_parts().at(index), book);
            const damage_split damage = fight.run();
            if (!best || damage.get_total() > best->get_damage().get_total()) {
                best = damage_result(damage, fight.best_chain().get_moves(), index, fight.get_sharpenings(), fight.best_chain().is_bouncing());
            }
        }
        if (!best) {
            throw std::invalid_argument("a monster without parts");
        }
        return *best;
    }
} // user_data
