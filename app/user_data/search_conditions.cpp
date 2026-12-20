#include "search_conditions.h"

#include <format>

std::string user_data::search_conditions::suggested_name() const {
    return condition_text(condition);
}

std::string user_data::search_conditions::describe() const {
    return suggested_name() + "; " + hunter_text();
}

std::string user_data::search_conditions::hunter_text() const {
    std::string text = std::string(blademaster ? "blademaster" : "gunner") + ", " + (male ? "male" : "female") + ", ";
    if (!weapon_name.empty()) {
        return text + "weapon " + weapon_name;
    }
    return std::format("{}{} weapon slot{}", text, weapon_decoration_slots, weapon_decoration_slots == 1 ? "" : "s");
}
