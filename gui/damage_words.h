//
// What the tooltips say of the damage and the affinity, the same in Choose Weapon and on a card
//

#ifndef SETSMITH_DAMAGE_WORDS_H
#define SETSMITH_DAMAGE_WORDS_H

#include <string>
#include <vector>

#include <QString>

#include "damage/damage_result.h"
#include "damage/target.h"
#include "search_session/weapon_damage.h"
#include "search_session/weapon_in_set.h"
#include "shown_gear.h"

// what the numbers of many weapons count, every fight has its own length
[[nodiscard]] QString damage_header(const user_data::target& monster);

// what is done one after another, with repeats told once
[[nodiscard]] QString chain_text(const std::vector<std::string>& moves);

// the damage for its tooltip
[[nodiscard]] shown_damage damage_of(const user_data::damage_result& result, const user_data::target& monster, bool low_health = false);
[[nodiscard]] shown_damage damage_of(const user_data::weapon_damage& damage, const user_data::target& monster);

// empty when Sharpness +1 adds nothing to the affinity
[[nodiscard]] QString affinity_tip(const user_data::weapon_in_set& weapon);

#endif //SETSMITH_DAMAGE_WORDS_H
