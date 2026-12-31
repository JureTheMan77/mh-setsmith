//
// The words for what the vendors sell and what it takes.
//

#ifndef SETSMITH_VENDOR_WORDS_H
#define SETSMITH_VENDOR_WORDS_H

#include <optional>
#include <vector>

#include <QString>

#include "condition_line.h"
#include "reference/farm_place.h"
#include "reference/gift_row.h"
#include "reference/meal_row.h"
#include "reference/offer_row.h"
#include "reference/reference_book.h"
#include "reference/unlock_rule.h"

namespace vendor_words {
    // a line for each of two quests, one for more of them; one without text for what is there from the start
    [[nodiscard]] std::vector<condition_line> conditions(const user_data::reference_book& book, const std::optional<user_data::unlock_rule>& after);

    // after quests or for a deed
    [[nodiscard]] std::vector<condition_line> gift_conditions(const user_data::reference_book& book, const user_data::gift_row& gift);

    [[nodiscard]] QString villager_name(user_data::villager giver);

    // the same in one line, "From the start" without a condition
    [[nodiscard]] QString stage(const user_data::reference_book& book, const std::optional<user_data::unlock_rule>& after);

    // "750–1,500z", over the offers that have it
    [[nodiscard]] QString price(const user_data::offer_row& row);

    // "1,500 pts"
    [[nodiscard]] QString points(int value);

    // "Health +50"
    [[nodiscard]] QString effect(user_data::meal_effect effect, int value);

    // "4.8%" or "0–2.4%"
    [[nodiscard]] QString chance(double least, double most);

    [[nodiscard]] QString farm_name(user_data::farm_place place);

    [[nodiscard]] QString food_name(user_data::food_kind kind);

    // "Health +50, Dragon res +5"
    [[nodiscard]] QString effects(const user_data::meal_row& meal);
}

#endif //SETSMITH_VENDOR_WORDS_H
