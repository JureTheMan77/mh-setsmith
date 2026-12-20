//
// What a goal holds: the set with the hunter it was found for, its weapon, the skills searched for and the player's choices.
//

#ifndef MHFU_APP_GOAL_CONTENT_H
#define MHFU_APP_GOAL_CONTENT_H

#include <string>
#include <utility>
#include <vector>

#include "named_choices.h"
#include "saved_set.h"

namespace user_data {
    class goal_content {
    private:
        bool blademaster;
        bool male;
        saved_set set;
        std::string weapon_name; // empty for a set without a weapon
        std::vector<std::string> desired_thresholds;
        named_choices choices;

    public:
        goal_content(const bool blademaster, const bool male, saved_set set, std::string weapon_name, std::vector<std::string> desired_thresholds, named_choices choices)
            : blademaster(blademaster), male(male), set(std::move(set)), weapon_name(std::move(weapon_name)), desired_thresholds(std::move(desired_thresholds)),
              choices(std::move(choices)) {
        }

        [[nodiscard]] bool is_blademaster() const {
            return blademaster;
        }

        [[nodiscard]] bool is_male() const {
            return male;
        }

        [[nodiscard]] const saved_set& get_set() const {
            return set;
        }

        [[nodiscard]] const std::string& get_weapon_name() const {
            return weapon_name;
        }

        [[nodiscard]] const std::vector<std::string>& get_desired_thresholds() const {
            return desired_thresholds;
        }

        [[nodiscard]] const named_choices& get_choices() const {
            return choices;
        }

        // the hunter, the pieces, the decorations by place and the weapon alike, names regardless of case
        [[nodiscard]] bool is_same_set(const goal_content& other) const;

        [[nodiscard]] bool operator==(const goal_content&) const = default;
    };
} // user_data

#endif //MHFU_APP_GOAL_CONTENT_H
