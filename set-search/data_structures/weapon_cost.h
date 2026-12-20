//
// the steps of a path and what they take together
//

#ifndef MHFU_SET_SEARCH_WEAPON_COST_H
#define MHFU_SET_SEARCH_WEAPON_COST_H
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "material_amount.h"
#include "material_totals.h"
#include "weapon_step.h"

namespace data_structures {
    class weapon_cost {
    private:
        //// these fields cannot be changed
        std::vector<weapon_step> steps;
        ////
    public:
        explicit weapon_cost(std::vector<weapon_step> steps)
            : steps(std::move(steps)) {
        }

        [[nodiscard]] const std::vector<weapon_step>& get_steps() const {
            return steps;
        }

        [[nodiscard]] std::uint64_t get_total_price() const {
            std::uint64_t total = 0;
            for (const weapon_step& step : steps) {
                total += step.get_price();
            }
            return total;
        }

        // the steps the player pays for, an owned start is not one
        [[nodiscard]] std::size_t get_bought_step_count() const {
            return static_cast<std::size_t>(std::ranges::count_if(steps, [](const weapon_step& step) { return step.get_kind() != step_kind::owned; }));
        }

        // one entry per item, ordered by item id
        [[nodiscard]] std::vector<material_amount> get_total_materials() const {
            std::vector<std::vector<material_amount>> lists;
            for (const weapon_step& step : steps) {
                lists.push_back(step.get_materials());
            }
            return material_totals(lists);
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_WEAPON_COST_H
