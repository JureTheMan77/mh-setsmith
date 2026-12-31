#include "kitchen_sheets.h"

#include <optional>
#include <utility>
#include <vector>

#include "felyne_looks.h"
#include "vendor_words.h"

namespace {
    using user_data::food_kind;
    using user_data::kitchen_table;
    using user_data::loaded_game;
    using user_data::meal_effect;
    using user_data::weapon_attribute;

    int item_named(const loaded_game& game, const std::string& name) {
        return game.find_item(name).value_or(0);
    }

    sheet_line line_of(const loaded_game& game, const food_kind food, QString value = {}) {
        return sheet_line(item_named(game, felyne_looks::item_of(food)), vendor_words::food_name(food), std::move(value));
    }

    sheet_part ingredients_of(const kitchen_table& cooked, const food_kind food, const QString& heading) {
        std::vector<sheet_line> lines;
        for (const user_data::ingredient_row& one : cooked.get_ingredients()) {
            if (one.get_kind() == food) {
                lines.emplace_back(std::nullopt, QString::fromStdString(one.get_name()), qtTrId("owned.level-of").arg(one.get_cook_level()));
            }
        }
        return {heading, std::move(lines)};
    }
}

sheet_icon kitchen_sheets::icon_of(const loaded_game& game, const meal_effect effect) {
    switch (effect) {
        case meal_effect::fire: return weapon_attribute::fire;
        case meal_effect::water: return weapon_attribute::water;
        case meal_effect::thunder: return weapon_attribute::thunder;
        case meal_effect::ice: return weapon_attribute::ice;
        case meal_effect::dragon: return weapon_attribute::dragon;
        case meal_effect::attack:
        case meal_effect::defence:
        case meal_effect::health:
        case meal_effect::stamina: break;
    }
    return item_named(game, felyne_looks::item_of(effect));
}

shown_sheet kitchen_sheets::of_food(const loaded_game& game, const kitchen_table& cooked, const food_kind food) {
    std::vector<sheet_line> meals;
    for (const user_data::meal_row& meal : cooked.get_meals()) {
        if (meal.get_first() == food || meal.get_second() == food) {
            meals.push_back(line_of(game, meal.get_first() == food ? meal.get_second() : meal.get_first(), vendor_words::effects(meal)));
        }
    }
    std::vector<sheet_part> parts;
    if (sheet_part ingredients = ingredients_of(cooked, food, qtTrId("vendor.ingredients")); !ingredients.get_lines().empty()) {
        parts.push_back(std::move(ingredients));
    }
    if (!meals.empty()) {
        parts.emplace_back(qtTrId("vendor.with"), std::move(meals));
    }
    return {{line_of(game, food)}, std::move(parts)};
}

shown_sheet kitchen_sheets::of_meal(const loaded_game& game, const kitchen_table& cooked, const user_data::meal_row& meal, const food_kind first) {
    const food_kind second = meal.get_first() == first ? meal.get_second() : meal.get_first();
    std::vector<sheet_line> effects;
    for (const auto& [effect, value] : meal.get_effects()) {
        effects.emplace_back(icon_of(game, effect), vendor_words::effect(effect, value), QString(), value < 0 ? sheet_tone::bad : sheet_tone::good);
    }
    std::vector<sheet_part> parts{{{}, std::move(effects)}};
    for (const food_kind food : first == second ? std::vector{first} : std::vector{first, second}) {
        if (sheet_part ingredients = ingredients_of(cooked, food, vendor_words::food_name(food)); !ingredients.get_lines().empty()) {
            parts.push_back(std::move(ingredients));
        }
    }
    return {{line_of(game, first), line_of(game, second)}, std::move(parts)};
}

shown_sheet kitchen_sheets::of_skill(const loaded_game& game, const std::string& item, const QString& name, const QString& description) {
    return {{sheet_line(item_named(game, item), name)}, {}, description};
}
