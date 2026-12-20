//
// the upgrade steps of one piece from a level on, and what they take together
//

#ifndef MHFU_SET_SEARCH_ARMOR_UPGRADE_H
#define MHFU_SET_SEARCH_ARMOR_UPGRADE_H

#include <cstdint>
#include <utility>
#include <vector>

#include "armor_upgrade_step.h"
#include "material_amount.h"
#include "material_totals.h"

namespace data_structures {
    class armor_upgrade {
    private:
        //// these fields cannot be changed
        int defence; // at the level the steps start from
        int max_defence; // after the last step
        std::vector<armor_upgrade_step> steps;
        ////

    public:
        armor_upgrade(const int defence, const int max_defence, std::vector<armor_upgrade_step> steps)
            : defence(defence), max_defence(max_defence), steps(std::move(steps)) {
        }

        [[nodiscard]] int get_defence() const {
            return defence;
        }

        [[nodiscard]] int get_max_defence() const {
            return max_defence;
        }

        [[nodiscard]] const std::vector<armor_upgrade_step>& get_steps() const {
            return steps;
        }

        [[nodiscard]] std::uint64_t get_total_price() const {
            std::uint64_t total = 0;
            for (const armor_upgrade_step& step : steps) {
                total += step.get_price();
            }
            return total;
        }

        // one entry per sphere, ordered by item id
        [[nodiscard]] std::vector<material_amount> get_total_materials() const {
            std::vector<std::vector<material_amount>> spheres;
            for (const armor_upgrade_step& step : steps) {
                spheres.push_back({step.get_sphere()});
            }
            return material_totals(spheres);
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_ARMOR_UPGRADE_H
