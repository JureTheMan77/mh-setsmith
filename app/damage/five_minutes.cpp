#include "five_minutes.h"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "blade_minutes.h"
#include "bow_shots.h"
#include "bowgun_shots.h"
#include "class_plan.h"
#include "mixed_fight.h"
#include "shot_reach.h"
#include "target_choice.h"

namespace user_data {
    namespace {
        damage_result shot_minutes(const attacker& weapon, const target& monster, const move_book& book) {
            const bool bow = weapon.get_class() == data_structures::weapon_class::bow;
            const target_choice choice(monster, shot_reaches(weapon, book), false);
            std::vector<std::optional<damage_result>> found;
            std::vector<double> rates;
            std::vector<double> to_parts;
            for (const aim_option& one : choice.get_options()) {
                found.push_back(bow ? bow_shots(weapon, monster, one.part, book, one.low) : bowgun_shots(weapon, monster, one.part, book, one.low));
                const damage_split done = found.back() ? found.back()->get_damage() : damage_split();
                rates.push_back(done.get_total() / fight_frames);
                to_parts.push_back((done.get_total() - done.get(damage_source::poison)) / fight_frames);
            }
            if (monster.get_motion().empty() && std::ranges::none_of(found, [](const std::optional<damage_result>& one) { return one.has_value(); })) {
                throw std::invalid_argument("a monster no shot hits");
            }
            const chosen_shares shares = choice.best(rates, to_parts);
            std::vector<std::pair<double, damage_result>> fights;
            for (std::size_t option = 0; option < found.size(); option++) {
                if (found.at(option)) {
                    fights.emplace_back(shares.get_shares().at(option), std::move(*found.at(option)));
                }
            }
            return mixed_fight(fights, monster.get_rank().get_damage());
        }
    }

    damage_result five_minutes(const attacker& weapon, const target& monster, const move_book& book) {
        const bool shoots = weapon.get_class() == data_structures::weapon_class::bow || data_structures::is_bowgun(weapon.get_class());
        return shoots ? shot_minutes(weapon, monster, book) : blade_minutes(weapon, monster, book);
    }
} // user_data
