//
// The items whose icons stand for foods, meals and skills of Felynes, the game has no pictures of its own for them
//

#ifndef SETSMITH_FELYNE_LOOKS_H
#define SETSMITH_FELYNE_LOOKS_H

#include <string>

#include "reference/food_kind.h"
#include "reference/meal_effect.h"

namespace felyne_looks {
    [[nodiscard]] std::string item_of(user_data::food_kind kind);

    // empty for the elements, they have icons of their own
    [[nodiscard]] std::string item_of(user_data::meal_effect effect);

    // empty for a skill the list does not have
    [[nodiscard]] std::string item_of(const std::string& skill);
}

#endif //SETSMITH_FELYNE_LOOKS_H
