//
// What the tooltips in the kitchen tell of a food, of two cooked together and of a skill
//

#ifndef SETSMITH_KITCHEN_SHEETS_H
#define SETSMITH_KITCHEN_SHEETS_H

#include <string>

#include <QString>

#include "reference/kitchen_table.h"
#include "search_session/loaded_game.h"
#include "shown_sheet.h"

namespace kitchen_sheets {
    // the icon of an effect of a meal
    [[nodiscard]] sheet_icon icon_of(const user_data::loaded_game& game, user_data::meal_effect effect);

    // its ingredients and what the other foods make with it
    [[nodiscard]] shown_sheet of_food(const user_data::loaded_game& game, const user_data::kitchen_table& cooked, user_data::food_kind food);

    // what it does and what to cook it from, the food that is not the first of the meal may stand first
    [[nodiscard]] shown_sheet of_meal(const user_data::loaded_game& game, const user_data::kitchen_table& cooked, const user_data::meal_row& meal, user_data::food_kind first);

    // item is the one whose icon the skill has
    [[nodiscard]] shown_sheet of_skill(const user_data::loaded_game& game, const std::string& item, const QString& name, const QString& description);
}

#endif //SETSMITH_KITCHEN_SHEETS_H
