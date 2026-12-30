#include "weapon_damage.h"

#include <algorithm>
#include <stdexcept>

#include "damage/five_minutes.h"
#include "damage/low_health.h"
#include "weapon_in_set.h"

namespace user_data {
    weapon_damage damage_with_skills(const weapon_stats& stats, const std::set<int>& thresholds, const data_structures::bowgun_state& state, const target& monster, const move_book& book,
                                     const bool close_coating, const std::optional<worn_defence>& defence) {
        if (!monster.is_simulated()) {
            throw std::invalid_argument("The fights of " + monster.get_name() + " are not known yet");
        }
        // nobody is near when there is no monster
        const bool close = close_coating && !monster.get_name().empty();
        const auto counted = [&](const std::set<int>& reached, const std::optional<int> whole) { return five_minutes(attacker_with(stats, reached, state).with_close_coating(close).with_defence(whole), monster, book); };
        const damage_result plain = counted({}, defence.transform(&worn_defence::plain));
        // the damage is the same without a skill that changes it, and half of the work
        const bool changed = (defence && defence->plain != defence->with_skills && monster.has_attacks()) || std::ranges::any_of(thresholds, [&](const int threshold) { return changes_weapon(threshold, stats.get_class()); });
        return {plain, changed ? counted(thresholds, defence.transform(&worn_defence::with_skills)) : plain, fights_at_low_health(thresholds)};
    }
} // user_data
