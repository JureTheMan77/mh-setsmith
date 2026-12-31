//
// An ingredient of the kitchen.
//

#ifndef MHFU_APP_INGREDIENT_ROW_H
#define MHFU_APP_INGREDIENT_ROW_H

#include <string>
#include <utility>

#include "food_kind.h"

namespace user_data {
    class ingredient_row {
    private:
        //// these fields cannot be changed
        std::string name;
        food_kind kind;
        int cook_level;
        ////

    public:
        ingredient_row(std::string name, const food_kind kind, const int cook_level)
            : name(std::move(name)), kind(kind), cook_level(cook_level) {
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] food_kind get_kind() const {
            return kind;
        }

        // of the first cook
        [[nodiscard]] int get_cook_level() const {
            return cook_level;
        }
    };
} // user_data

#endif //MHFU_APP_INGREDIENT_ROW_H
