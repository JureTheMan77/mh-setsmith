//
// A weapon with and without the skills of a set, by the rules of the game.
//

#ifndef MHFU_APP_WEAPON_IN_SET_H
#define MHFU_APP_WEAPON_IN_SET_H

#include <set>
#include <utility>

#include "data_structures/bowgun_state.h"
#include "data_structures/weapon_class.h"
#include "weapon_stats.h"
#include "weapon_values.h"

namespace user_data {
    class weapon_in_set {
    private:
        //// these fields cannot be changed
        weapon_values plain;
        weapon_values with_skills;
        int sharpness_difference;
        int colour;
        ////

    public:
        weapon_in_set(weapon_values plain, weapon_values with_skills, const int sharpness_difference, const int colour)
            : plain(std::move(plain)), with_skills(std::move(with_skills)), sharpness_difference(sharpness_difference), colour(colour) {
        }

        // with the attachments, without the skills
        [[nodiscard]] const weapon_values& get_plain() const {
            return plain;
        }

        [[nodiscard]] const weapon_values& get_with_skills() const {
            return with_skills;
        }

        // how much longer the skills make the bar, in the units of the lengths
        [[nodiscard]] int sharpness_change() const {
            return sharpness_difference;
        }

        // with skills, 0 red to 6 purple, -1 without sharpness
        [[nodiscard]] int top_colour() const {
            return colour;
        }
    };

    // the thresholds are ids of reached ones; skills that depend on the health of the hunter are left out
    [[nodiscard]] weapon_in_set weapon_with_skills(const weapon_stats& stats, const std::set<int>& thresholds, const data_structures::bowgun_state& state);

    // whether the threshold can change what weapon_with_skills gives for a weapon of this class
    [[nodiscard]] bool changes_weapon(int threshold, data_structures::weapon_class kind);
} // user_data

#endif //MHFU_APP_WEAPON_IN_SET_H
