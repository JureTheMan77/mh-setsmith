//
// The ways the player picked on a card, by row.
//

#ifndef MHFU_APP_COST_CHOICES_H
#define MHFU_APP_COST_CHOICES_H

#include <map>
#include <optional>
#include <utility>

#include "cost_row_kind.h"
#include "data_structures/bowgun_state.h"
#include "cost_way.h"

namespace user_data {
    class cost_choices {
    private:
        //// these fields cannot be changed
        std::map<std::pair<cost_row_kind, int>, cost_way> ways;
        std::map<int, data_structures::bowgun_state> bowgun_targets; // by weapon id
        ////

    public:
        cost_choices() = default;

        [[nodiscard]] const std::map<std::pair<cost_row_kind, int>, cost_way>& get_ways() const {
            return ways;
        }

        [[nodiscard]] const std::map<int, data_structures::bowgun_state>& get_bowgun_targets() const {
            return bowgun_targets;
        }

        // a copy where the row has this way instead of any earlier one
        [[nodiscard]] cost_choices with_way(cost_row_kind kind, int id, cost_way way) const;

        [[nodiscard]] std::optional<cost_way> find(cost_row_kind kind, int id) const;

        // a copy where the bowgun is refitted to this state instead of any earlier one
        [[nodiscard]] cost_choices with_bowgun_target(int weapon_id, data_structures::bowgun_state target) const;

        [[nodiscard]] std::optional<data_structures::bowgun_state> find_bowgun_target(int weapon_id) const;

        // a copy without the way and the bowgun target of this weapon
        [[nodiscard]] cost_choices without_weapon(int weapon_id) const;
    };
} // user_data

#endif //MHFU_APP_COST_CHOICES_H
