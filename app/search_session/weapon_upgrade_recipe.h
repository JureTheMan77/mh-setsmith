//
// What the smithy takes to make a weapon out of another one.
//

#ifndef MHFU_APP_WEAPON_UPGRADE_RECIPE_H
#define MHFU_APP_WEAPON_UPGRADE_RECIPE_H

#include <utility>
#include <vector>

#include "data_structures/material_amount.h"

namespace user_data {
    class weapon_upgrade_recipe {
    private:
        //// these fields cannot be changed
        std::vector<int> from;
        std::vector<data_structures::material_amount> materials;
        ////

    public:
        weapon_upgrade_recipe(std::vector<int> from, std::vector<data_structures::material_amount> materials) : from(std::move(from)), materials(std::move(materials)) {
        }

        // the ids of the weapons, any of them will do
        [[nodiscard]] const std::vector<int>& get_from() const {
            return from;
        }

        [[nodiscard]] const std::vector<data_structures::material_amount>& get_materials() const {
            return materials;
        }
    };
} // user_data

#endif //MHFU_APP_WEAPON_UPGRADE_RECIPE_H
