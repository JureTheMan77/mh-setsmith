//
// Gear that takes a material, with the way it does.
//

#ifndef MHFU_APP_MATERIAL_USE_H
#define MHFU_APP_MATERIAL_USE_H

#include "data_structures/step_kind.h"
#include "search_session/gear_ref.h"

namespace user_data {
    class material_use {
    private:
        //// these fields cannot be changed
        gear_ref gear;
        data_structures::step_kind way;
        int amount;
        ////

    public:
        material_use(const gear_ref& gear, const data_structures::step_kind way, const int amount) : gear(gear), way(way), amount(amount) {
        }

        [[nodiscard]] const gear_ref& get_gear() const {
            return gear;
        }

        // forge, ticket or upgrade
        [[nodiscard]] data_structures::step_kind get_way() const {
            return way;
        }

        [[nodiscard]] int get_amount() const {
            return amount;
        }

        [[nodiscard]] bool operator==(const material_use&) const = default;
    };
} // user_data

#endif //MHFU_APP_MATERIAL_USE_H
