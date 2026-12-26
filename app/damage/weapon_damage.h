//
// The damage of a hundred attacks on a target without resistances.
//

#ifndef MHFU_APP_WEAPON_DAMAGE_H
#define MHFU_APP_WEAPON_DAMAGE_H

#include <vector>

#include "damage_part.h"
#include "data_structures/weapon_class.h"
#include "search_session/bow_shot.h"
#include "search_session/weapon_sharpness.h"

namespace user_data {
    // the parts add up to the damage, the ones that change nothing are left out
    [[nodiscard]] int total_of(const std::vector<damage_part>& parts);

    // attack and element are the raw numbers of the game, affinity is without what the colour of the blade adds

    // a hundred hits with the average attack of the class, the blade wears down;
    // one element for the weapon, or one for each of two swords
    [[nodiscard]] std::vector<damage_part> blade_damage(data_structures::weapon_class kind, int attack, int affinity, const std::vector<int>& elements, const weapon_sharpness& sharpness,
                                                        int level, bool sharp_sword);

    // a hundred shots at the charge that does the most, from the critical distance
    [[nodiscard]] std::vector<damage_part> bow_damage(int attack, int affinity, int element, const std::vector<bow_shot>& shots);

    // a hundred shots of Normal S Lv2 from the critical distance, shot_bonus in percent
    [[nodiscard]] std::vector<damage_part> bowgun_damage(int attack, int affinity, int shot_bonus);
} // user_data

#endif //MHFU_APP_WEAPON_DAMAGE_H
