//
// A goal read against the current game data: its set, weapon and choices where everything named is still there.
//

#ifndef MHFU_APP_RESOLVED_GOAL_H
#define MHFU_APP_RESOLVED_GOAL_H

#include <optional>
#include <utility>
#include <vector>

#include "data_structures/armor_set.h"
#include "goal_set.h"
#include "missing_name.h"
#include "user_data/cost_choices.h"

namespace user_data {
    class resolved_goal {
    private:
        goal_set goal;
        // nothing where a piece, a decoration or the weapon is missing
        std::optional<data_structures::armor_set> set;
        std::optional<int> weapon_id;
        // only the choices the game data still knows
        cost_choices choices;
        // in the order they first appear, each once
        std::vector<missing_name> missing;

    public:
        resolved_goal(goal_set goal, std::optional<data_structures::armor_set> set, const std::optional<int> weapon_id, cost_choices choices,
                      std::vector<missing_name> missing)
            : goal(std::move(goal)), set(std::move(set)), weapon_id(weapon_id), choices(std::move(choices)), missing(std::move(missing)) {
        }

        [[nodiscard]] const goal_set& get_goal() const {
            return goal;
        }

        [[nodiscard]] const std::optional<data_structures::armor_set>& get_set() const {
            return set;
        }

        [[nodiscard]] std::optional<int> get_weapon_id() const {
            return weapon_id;
        }

        [[nodiscard]] const cost_choices& get_choices() const {
            return choices;
        }

        [[nodiscard]] const std::vector<missing_name>& get_missing() const {
            return missing;
        }
    };
} // user_data

#endif //MHFU_APP_RESOLVED_GOAL_H
