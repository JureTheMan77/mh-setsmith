//
// Created by jure on 20. 02. 26.
//

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>

#include "commands.h"
#include "common/string_tools.h"

namespace {
    // the queries are part of the program, so it runs from any directory
    constexpr char all_armor_pieces_sql[] = {
#embed "all_armor_pieces.sql"
    };
    constexpr char all_decorations_sql[] = {
#embed "all_decorations.sql"
    };
    constexpr char all_skills_sql[] = {
#embed "all_skills.sql"
    };
    constexpr char all_skill_thresholds_sql[] = {
#embed "all_skill_thresholds.sql"
    };
    constexpr char all_armor_piece_skills_sql[] = {
#embed "all_armor_piece_skills.sql"
    };
    constexpr char all_decoration_skills_sql[] = {
#embed "all_decoration_skills.sql"
    };
    constexpr char all_weapons_sql[] = {
#embed "all_weapons.sql"
    };
    constexpr char all_weapon_upgrades_sql[] = {
#embed "all_weapon_upgrades.sql"
    };
    constexpr char all_weapon_materials_sql[] = {
#embed "all_weapon_materials.sql"
    };
    constexpr char all_items_sql[] = {
#embed "all_items.sql"
    };
    constexpr char all_armor_piece_recipes_sql[] = {
#embed "all_armor_piece_recipes.sql"
    };
    constexpr char all_decoration_recipes_sql[] = {
#embed "all_decoration_recipes.sql"
    };
    constexpr char all_armor_prices_sql[] = {
#embed "all_armor_prices.sql"
    };
    constexpr char all_decoration_amounts_sql[] = {
#embed "all_decoration_amounts.sql"
    };
    constexpr char all_decoration_prices_sql[] = {
#embed "all_decoration_prices.sql"
    };
    constexpr char all_armor_piece_amounts_sql[] = {
#embed "all_armor_piece_amounts.sql"
    };
    constexpr char all_armor_upgrades_sql[] = {
#embed "all_armor_upgrades.sql"
    };
    constexpr char all_felyne_armor_sql[] = {
#embed "all_felyne_armor.sql"
    };
    constexpr char all_weapon_draws_sql[] = {
#embed "all_weapon_draws.sql"
    };
    constexpr char all_felyne_weapons_sql[] = {
#embed "all_felyne_weapons.sql"
    };
    constexpr char quest_name_sql[] = {
#embed "quest_name.sql"
    };
    constexpr char default_excluded_pieces_sql[] = {
#embed "default_excluded_pieces.sql"
    };
}

std::string db::commands::text(const std::string& file_name, const std::string_view embedded) {
    const char* folder = std::getenv("SETSMITH_SQL_DIR");
    if (folder == nullptr || *folder == '\0') {
        return std::string(embedded);
    }
    const std::filesystem::path path = std::filesystem::path(folder) / file_name;
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        // an empty command would otherwise reach SQLite as a nonsensical error
        throw std::runtime_error("Cannot open SQL file: " + util::string_tools::path_text(path));
    }
    std::ostringstream content;
    content << file.rdbuf();
    return content.str();
}

std::string db::commands::all_armor_pieces() {
    return text("all_armor_pieces.sql", {all_armor_pieces_sql, sizeof all_armor_pieces_sql});
}

std::string db::commands::all_decorations() {
    return text("all_decorations.sql", {all_decorations_sql, sizeof all_decorations_sql});
}

std::string db::commands::all_skills() {
    return text("all_skills.sql", {all_skills_sql, sizeof all_skills_sql});
}

std::string db::commands::all_skill_thresholds() {
    return text("all_skill_thresholds.sql", {all_skill_thresholds_sql, sizeof all_skill_thresholds_sql});
}

std::string db::commands::all_armor_piece_skills() {
    return text("all_armor_piece_skills.sql", {all_armor_piece_skills_sql, sizeof all_armor_piece_skills_sql});
}

std::string db::commands::all_decoration_skills() {
    return text("all_decoration_skills.sql", {all_decoration_skills_sql, sizeof all_decoration_skills_sql});
}

std::string db::commands::all_weapons() {
    return text("all_weapons.sql", {all_weapons_sql, sizeof all_weapons_sql});
}

std::string db::commands::all_weapon_upgrades() {
    return text("all_weapon_upgrades.sql", {all_weapon_upgrades_sql, sizeof all_weapon_upgrades_sql});
}

std::string db::commands::all_weapon_materials() {
    return text("all_weapon_materials.sql", {all_weapon_materials_sql, sizeof all_weapon_materials_sql});
}

std::string db::commands::all_items() {
    return text("all_items.sql", {all_items_sql, sizeof all_items_sql});
}

std::string db::commands::all_armor_piece_recipes() {
    return text("all_armor_piece_recipes.sql", {all_armor_piece_recipes_sql, sizeof all_armor_piece_recipes_sql});
}

std::string db::commands::all_decoration_recipes() {
    return text("all_decoration_recipes.sql", {all_decoration_recipes_sql, sizeof all_decoration_recipes_sql});
}

std::string db::commands::all_armor_prices() {
    return text("all_armor_prices.sql", {all_armor_prices_sql, sizeof all_armor_prices_sql});
}

std::string db::commands::all_decoration_amounts() {
    return text("all_decoration_amounts.sql", {all_decoration_amounts_sql, sizeof all_decoration_amounts_sql});
}

std::string db::commands::all_decoration_prices() {
    return text("all_decoration_prices.sql", {all_decoration_prices_sql, sizeof all_decoration_prices_sql});
}

std::string db::commands::all_armor_piece_amounts() {
    return text("all_armor_piece_amounts.sql", {all_armor_piece_amounts_sql, sizeof all_armor_piece_amounts_sql});
}

std::string db::commands::all_armor_upgrades() {
    return text("all_armor_upgrades.sql", {all_armor_upgrades_sql, sizeof all_armor_upgrades_sql});
}

std::string db::commands::all_felyne_armor() {
    return text("all_felyne_armor.sql", {all_felyne_armor_sql, sizeof all_felyne_armor_sql});
}

std::string db::commands::all_weapon_draws() {
    return text("all_weapon_draws.sql", {all_weapon_draws_sql, sizeof all_weapon_draws_sql});
}

std::string db::commands::all_felyne_weapons() {
    return text("all_felyne_weapons.sql", {all_felyne_weapons_sql, sizeof all_felyne_weapons_sql});
}

std::string db::commands::quest_name() {
    return text("quest_name.sql", {quest_name_sql, sizeof quest_name_sql});
}

std::string db::commands::default_excluded_pieces() {
    return text("default_excluded_pieces.sql", {default_excluded_pieces_sql, sizeof default_excluded_pieces_sql});
}
