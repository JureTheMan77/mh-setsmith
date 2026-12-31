//
// What two kinds of food do together.
//

#ifndef MHFU_APP_MEAL_ROW_H
#define MHFU_APP_MEAL_ROW_H

#include <utility>
#include <vector>

#include "food_kind.h"
#include "meal_effect.h"

namespace user_data {
    class meal_row {
    private:
        //// these fields cannot be changed
        food_kind first;
        food_kind second;
        std::vector<std::pair<meal_effect, int>> effects;
        ////

    public:
        meal_row(const food_kind first, const food_kind second, std::vector<std::pair<meal_effect, int>> effects)
            : first(first), second(second), effects(std::move(effects)) {
        }

        [[nodiscard]] food_kind get_first() const {
            return first;
        }

        [[nodiscard]] food_kind get_second() const {
            return second;
        }

        // a value below zero takes away
        [[nodiscard]] const std::vector<std::pair<meal_effect, int>>& get_effects() const {
            return effects;
        }
    };
} // user_data

#endif //MHFU_APP_MEAL_ROW_H
