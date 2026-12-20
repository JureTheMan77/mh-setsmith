//
// Created for the search parameters
//

#include "options.h"

#include <format>
#include <ranges>
#include <string_view>

#include "common/string_tools.h"

std::string cli::options::describe() const {
    std::string description = std::format("database {}\n{}, {}, rarity {}-{}, weapon slots {}{}, up to {} solutions, at most {} unwanted negative skills, {}",
                                          util::string_tools::path_text(database_file),
                                          request.get_hunter_class() == search_logic::hunter_class::blademaster ? "blademaster" : "gunner",
                                          request.get_hunter_sex() == search_logic::hunter_sex::male ? "male" : "female", excluded.get_min_rarity(), excluded.get_max_rarity(),
                                          request.get_weapon_decoration_slots(), weapon_name.transform([](const std::string& name) { return " (" + name + ")"; }).value_or(""),
                                          request.get_max_solutions(), request.get_max_negative_thresholds(),
                                          threads == 0 ? "one worker per core" : std::format("{} workers", threads));
    const auto add_list = [&description](const std::string& what, const std::vector<std::string>& names) {
        if (names.empty()) {
            return;
        }
        description += ", excluded " + what + ":";
        description += " " + (names | std::views::join_with(std::string_view(", ")) | std::ranges::to<std::string>());
    };
    add_list("pieces", excluded.get_piece_names());
    add_list("decorations", excluded.get_decoration_names());
    add_list("materials", excluded.get_material_names());
    description += "\nThresholds:";
    for (const std::string& threshold : get_desired_skill_thresholds()) {
        description += " [" + threshold + "]";
    }
    return description;
}
