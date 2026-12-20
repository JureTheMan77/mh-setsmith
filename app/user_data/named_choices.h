//
// The ways and bowgun targets the player chose on a goal's card, by name.
//

#ifndef MHFU_APP_NAMED_CHOICES_H
#define MHFU_APP_NAMED_CHOICES_H

#include <map>
#include <string>
#include <vector>

#include "data_structures/bowgun_state.h"
#include "named_row_way.h"

namespace user_data {
    class named_choices {
    private:
        std::vector<named_row_way> ways; // one per row, by kind and then by name
        std::map<std::string, data_structures::bowgun_state> bowgun_targets; // by weapon name

    public:
        named_choices() = default;

        // a later way of the same row wins
        named_choices(const std::vector<named_row_way>& ways, std::map<std::string, data_structures::bowgun_state> bowgun_targets);

        [[nodiscard]] const std::vector<named_row_way>& get_ways() const {
            return ways;
        }

        [[nodiscard]] const std::map<std::string, data_structures::bowgun_state>& get_bowgun_targets() const {
            return bowgun_targets;
        }

        // a copy where the row has this way instead of any earlier one, rows named alike regardless of case
        [[nodiscard]] named_choices with_way(named_row_way way) const;

        // a copy where the weapon is refitted to this target instead of any earlier one
        [[nodiscard]] named_choices with_bowgun_target(const std::string& weapon, data_structures::bowgun_state target) const;

        [[nodiscard]] bool operator==(const named_choices&) const = default;
    };
} // user_data

#endif //MHFU_APP_NAMED_CHOICES_H
