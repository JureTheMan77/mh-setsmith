#include "kitchen_reader.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <set>
#include <stdexcept>
#include <string_view>

#include "description_reader.h"

namespace {
    constexpr std::uint32_t most_cooks = 5;
    constexpr std::uint32_t food_kinds = 7;

    const std::string first_ingredient = "Meat Scraps";
    constexpr std::uint32_t ingredient_kinds = 0x09CCA9D0;
    constexpr std::uint32_t ingredients_of_cooks = 16;
    // by the level of the first cook from 1 on
    constexpr std::uint32_t offered_ingredients = 0x09CCAA20;
    constexpr std::uint32_t cook_levels = 9;

    constexpr std::uint32_t meal_prices = 0x09CCA518;

    // two pairs of effect and value and what the hunter says
    constexpr std::uint32_t meals = 0x09CCAA30;
    constexpr std::uint32_t meals_of_cooks = 28;
    constexpr std::uint32_t meal_length = 6;

    // the groups a Felyne draws its skills from
    constexpr std::uint32_t skill_groups = 0x09CCAEB8;
    constexpr std::uint32_t skill_group_sizes = 0x09CCAED0;
    constexpr std::uint32_t skill_group_count = 5;
    const std::string no_skill = "No Kitchen Skills";
    constexpr std::string_view skill_title = "     -"; // starts the description of a skill, its name and a hyphen follow

    std::size_t place_of(const std::vector<std::string>& texts, const std::string& wanted) {
        const auto found = std::ranges::find(texts, wanted);
        if (found == texts.end()) {
            throw std::runtime_error(std::format("The game has no text {}", wanted));
        }
        return static_cast<std::size_t>(found - texts.begin());
    }

    int level_for(const game::loaded_module& sub, const std::uint32_t place) {
        for (std::uint32_t level = 0; level < cook_levels; level++) {
            if (static_cast<std::uint32_t>(sub.u8(offered_ingredients + level)) > place) {
                return static_cast<int>(level) + 1;
            }
        }
        throw std::runtime_error(std::format("No cook has the ingredient {}", place));
    }

    void add_ingredients(const game::loaded_module& sub, const std::vector<std::string>& words, game::kitchen& out) {
        const std::size_t first = place_of(words, first_ingredient);
        for (std::uint32_t cooks = 0; cooks < most_cooks; cooks++) {
            for (std::uint32_t place = 0; place < ingredients_of_cooks; place++) {
                const std::uint32_t number = cooks * ingredients_of_cooks + place;
                const int kind = sub.u8(ingredient_kinds + number);
                if (kind >= static_cast<int>(food_kinds)) {
                    throw std::runtime_error(std::format("The ingredient {} is of the unknown kind {}", number, kind));
                }
                out.ingredients.push_back({words.at(first + number), static_cast<game::food_kind>(kind), static_cast<int>(cooks) + 1, level_for(sub, place)});
            }
        }
    }

    void add_meals(const game::loaded_module& sub, game::kitchen& out) {
        for (std::uint32_t cooks = 0; cooks < most_cooks; cooks++) {
            out.prices.push_back(sub.u16(meal_prices + 2 * cooks));
            std::uint32_t at = meals + cooks * meals_of_cooks * meal_length;
            for (std::uint32_t first = 0; first < food_kinds; first++) {
                for (std::uint32_t second = first; second < food_kinds; second++, at += meal_length) {
                    for (const std::uint32_t effect : {at, at + 2}) {
                        const int kind = sub.u8(effect);
                        if (kind > static_cast<int>(game::meal_effect::ice)) {
                            throw std::runtime_error(std::format("A meal has the unknown effect {} at {:#x}", kind, effect));
                        }
                        if (kind != 0) {
                            out.meals.push_back({static_cast<int>(cooks) + 1, static_cast<game::food_kind>(first), static_cast<game::food_kind>(second), static_cast<game::meal_effect>(kind), static_cast<std::int8_t>(sub.u8(effect + 1))});
                        }
                    }
                }
            }
        }
    }

    // a name without spaces and without the [Hi] of the stronger of two, the titles have neither
    std::string plain_name(const std::string_view name) {
        std::string out(name.substr(0, name.find('[')));
        std::erase(out, ' ');
        return out;
    }

    std::map<std::string, std::string> by_title(const std::vector<std::string>& texts) {
        std::map<std::string, std::string> out;
        for (const std::string& text : texts) {
            const std::size_t line = text.find('\n');
            const std::size_t end = text.rfind('-', line);
            if (text.starts_with(skill_title) && line != std::string::npos && end > skill_title.size()) {
                out.emplace(plain_name(std::string_view(text).substr(skill_title.size(), end - skill_title.size())), game::plain_description(text.substr(line + 1)));
            }
        }
        return out;
    }

    void add_skills(const game::loaded_module& sub, const std::vector<std::string>& names, const std::vector<std::string>& descriptions, game::kitchen& out) {
        const std::size_t first_name = place_of(names, no_skill);
        const std::map<std::string, std::string> described = by_title(descriptions);
        std::set<int> numbers;
        for (std::uint32_t group = 0; group < skill_group_count; group++) {
            const std::uint32_t list = sub.u32(skill_groups + 4 * group);
            for (std::uint32_t place = 0; place < static_cast<std::uint32_t>(sub.u8(skill_group_sizes + group)); place++) {
                numbers.insert(sub.u8(list + place));
            }
        }
        for (const int number : numbers) {
            const std::string& name = names.at(first_name + static_cast<std::size_t>(number));
            const auto found = described.find(plain_name(name));
            out.skills.push_back({number, name, found == described.end() ? std::string() : found->second});
        }
    }
}

game::kitchen game::read_kitchen(const loaded_module& sub, const std::vector<std::string>& names, const std::vector<std::string>& words, const std::vector<std::string>& descriptions) {
    kitchen out;
    add_ingredients(sub, words, out);
    add_meals(sub, out);
    add_skills(sub, names, descriptions, out);
    return out;
}
