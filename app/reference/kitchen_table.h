//
// What a number of Felynes can cook.
//

#ifndef MHFU_APP_KITCHEN_TABLE_H
#define MHFU_APP_KITCHEN_TABLE_H

#include <utility>
#include <vector>

#include "ingredient_row.h"
#include "meal_row.h"

namespace user_data {
    class kitchen_table {
    private:
        //// these fields cannot be changed
        int price;
        std::vector<ingredient_row> ingredients;
        std::vector<meal_row> meals;
        ////

    public:
        kitchen_table(const int price, std::vector<ingredient_row> ingredients, std::vector<meal_row> meals)
            : price(price), ingredients(std::move(ingredients)), meals(std::move(meals)) {
        }

        [[nodiscard]] int get_price() const {
            return price;
        }

        [[nodiscard]] const std::vector<ingredient_row>& get_ingredients() const {
            return ingredients;
        }

        // a pair that does nothing is left out
        [[nodiscard]] const std::vector<meal_row>& get_meals() const {
            return meals;
        }
    };
} // user_data

#endif //MHFU_APP_KITCHEN_TABLE_H
