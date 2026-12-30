//
// What a weapon does to a monster with and without the skills of a set.
//

#ifndef MHFU_APP_WEAPON_DAMAGE_H
#define MHFU_APP_WEAPON_DAMAGE_H

#include <optional>
#include <set>
#include <utility>

#include "damage/damage_result.h"
#include "damage/move_book.h"
#include "damage/target.h"
#include "data_structures/bowgun_state.h"
#include "weapon_stats.h"

namespace user_data {
    // of the hunter, without and with the skills
    struct worn_defence {
        int plain;
        int with_skills;
    };

    class weapon_damage {
    private:
        //// these fields cannot be changed
        damage_result plain;
        damage_result with_skills;
        bool low_health;
        ////

    public:
        weapon_damage(damage_result plain, damage_result with_skills, const bool low_health) : plain(std::move(plain)), with_skills(std::move(with_skills)), low_health(low_health) {
        }

        // with the attachments, without the skills
        [[nodiscard]] const damage_result& get_plain() const {
            return plain;
        }

        [[nodiscard]] const damage_result& get_with_skills() const {
            return with_skills;
        }

        // the skills count on little health
        [[nodiscard]] bool is_at_low_health() const {
            return low_health;
        }
    };

    // takes some milliseconds, longest for a hunting horn; for the arguments see weapon_with_skills, close_coating lets a bow use Close Range Coating,
    // the health a monster takes costs nothing without the defence
    [[nodiscard]] weapon_damage damage_with_skills(const weapon_stats& stats, const std::set<int>& thresholds, const data_structures::bowgun_state& state, const target& monster,
                                                   const move_book& book, bool close_coating = false, const std::optional<worn_defence>& defence = std::nullopt);
} // user_data

#endif //MHFU_APP_WEAPON_DAMAGE_H
