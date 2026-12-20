//
// the profiles no other profile of the same type beats, enough to tell whether any completion of a partial set has the slots it needs
//

#ifndef MHFU_SET_SEARCH_COMPLETION_FRONT_H
#define MHFU_SET_SEARCH_COMPLETION_FRONT_H
#include <array>
#include <map>
#include <vector>

#include "../data_structures/skill_threshold.h"
#include "condition_branches.h"
#include "partial_set.h"
#include "piece_group.h"
#include "piece_profile.h"

namespace search_logic {
    class completion_front {
    private:
        // per type, in the order of armor_piece_type, the profiles not dominated by another of the same type
        std::array<std::vector<piece_profile>, 5> front;
        // per type, the largest of every property over the front, each on its own
        std::array<int, 5> best_slots{};
        std::array<int, 5> best_torso_inc{};
        std::array<std::vector<int>, 5> best_points;
        condition_branches condition;
        std::vector<int> threshold_values;
        // per desired threshold, 0 when no decoration gives its skill
        std::vector<double> points_per_slot;

        // the slot check of best_value with the rows before next_type and the best of the front from it on, exact once every type has a row
        [[nodiscard]] bool may_fit(const partial_set& partial, const std::array<const piece_profile*, 5>& rows, size_t next_type) const;

        [[nodiscard]] bool completion_fits(const partial_set& partial, std::array<const piece_profile*, 5>& rows, size_t type_index) const;

    public:
        completion_front(const std::array<std::vector<piece_group>, 5>& groups, const condition_branches& condition_arg,
                         const std::map<int, double>& points_per_slot_per_skill);

        // whether some completion with the front rows has slots enough for the missing points, as best_value checks a full set
        [[nodiscard]] bool fits(const partial_set& partial) const;
    };
} // search_logic

#endif //MHFU_SET_SEARCH_COMPLETION_FRONT_H
