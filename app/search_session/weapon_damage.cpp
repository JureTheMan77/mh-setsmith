#include "weapon_damage.h"

#include <algorithm>

#include "damage/five_minutes.h"
#include "weapon_in_set.h"

namespace user_data {
    weapon_damage damage_with_skills(const weapon_stats& stats, const std::set<int>& thresholds, const data_structures::bowgun_state& state, const target& monster, const move_book& book) {
        const damage_result plain = five_minutes(attacker_with(stats, {}, state), monster, book);
        // the damage is the same without a skill that changes it, and half of the work
        const bool changed = std::ranges::any_of(thresholds, [&](const int threshold) { return changes_weapon(threshold, stats.get_class()); });
        return {plain, changed ? five_minutes(attacker_with(stats, thresholds, state), monster, book) : plain};
    }
} // user_data
