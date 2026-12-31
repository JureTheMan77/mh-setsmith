//
// What the Felynes of the kitchen cook and what it does.
//

#ifndef MHFU_ASS_DB_KITCHEN_READER_H
#define MHFU_ASS_DB_KITCHEN_READER_H

#include <string>
#include <vector>

#include "loaded_module.h"

namespace game {
    enum class food_kind { meat, vegetable, fish, bran, fruit, milk, drink };
    enum class meal_effect { attack = 1, defence, health, stamina, fire, water, thunder, dragon, ice };

    struct ingredient {
        std::string name;
        food_kind kind;
        int cooks; // how many have to cook
        int cook_level; // of the first one
    };

    // a pair without an effect is not there
    struct meal {
        int cooks;
        food_kind first;
        food_kind second;
        meal_effect effect;
        int value;
    };

    struct felyne_skill {
        int number;
        std::string name;
        std::string description; // empty where the guides leave it out
    };

    struct kitchen {
        std::vector<ingredient> ingredients;
        std::vector<int> prices; // of a meal by the number of cooks less one
        std::vector<meal> meals;
        std::vector<felyne_skill> skills; // those a Felyne can have
    };

    // names are the texts of the skills, words those of the menus and descriptions those of the guides
    [[nodiscard]] kitchen read_kitchen(const loaded_module& sub, const std::vector<std::string>& names, const std::vector<std::string>& words, const std::vector<std::string>& descriptions);
}

#endif //MHFU_ASS_DB_KITCHEN_READER_H
