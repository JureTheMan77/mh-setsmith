//
// Created by jure on 20. 02. 26.
//

#include "controller.h"

#include <format>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "commands.h"
#include "common/felyne_quests.h"
#include "common/schema_version.h"
#include "common/sqlite_statement.h"
#include "common/string_tools.h"

namespace {
    // owner id, then skill id and points, in the order of the query
    std::map<int, std::map<int, int>> read_skills_by_owner(const common::sqlite_database& database, const std::string& command) {
        common::sqlite_statement query = database.prepare(command);
        std::map<int, std::map<int, int>> result;
        while (query.step()) {
            result[query.column_int(0)].emplace(query.column_int(1), query.column_int(2));
        }
        return result;
    }

    std::map<int, int> skills_of(const std::map<int, std::map<int, int>>& skills_by_owner, const int owner_id) {
        const auto skills = skills_by_owner.find(owner_id);
        return skills != skills_by_owner.end() ? skills->second : std::map<int, int>();
    }

    std::map<int, data_structures::skill_with_thresholds> read_skills(const common::sqlite_database& database) {
        // ascending by value within a skill, as the query orders them
        std::map<int, std::vector<data_structures::skill_threshold>> thresholds_by_skill;
        common::sqlite_statement thresholds = database.prepare(db::commands::all_skill_thresholds());
        while (thresholds.step()) {
            const int skill_id = thresholds.column_int(0);
            thresholds_by_skill[skill_id].emplace_back(skill_id, thresholds.column_int(1), thresholds.column_text(2), thresholds.column_int(3));
        }

        std::map<int, data_structures::skill_with_thresholds> skills;
        common::sqlite_statement query = database.prepare(db::commands::all_skills());
        while (query.step()) {
            const int skill_id = query.column_int(0);
            const auto found = thresholds_by_skill.find(skill_id);
            skills.emplace(skill_id, found != thresholds_by_skill.end()
                                         ? data_structures::skill_with_thresholds(skill_id, query.column_text(1), found->second)
                                         : data_structures::skill_with_thresholds(skill_id, query.column_text(1)));
        }
        return skills;
    }

    // owner id to its recipes in the order of the variants, each recipe the item ids in the order of the query
    std::map<int, std::vector<std::vector<int>>> read_recipes(const common::sqlite_database& database, const std::string& command) {
        common::sqlite_statement query = database.prepare(command);
        std::map<int, std::map<int, std::vector<int>>> by_variant;
        while (query.step()) {
            by_variant[query.column_int(0)][query.column_int(1)].push_back(query.column_int(2));
        }
        std::map<int, std::vector<std::vector<int>>> recipes;
        for (auto& [owner, variants] : by_variant) {
            for (auto& [variant, items] : variants) {
                recipes[owner].push_back(std::move(items));
            }
        }
        return recipes;
    }
}

void db::controller::require_current_schema(const common::sqlite_database& database) {
    common::sqlite_statement query = database.prepare("PRAGMA user_version");
    const int version = query.step() ? query.column_int(0) : 0;
    if (version != common::SCHEMA_VERSION) {
        throw std::runtime_error(std::format("The file holds structure version {}, this program reads version {}. Run setsmith-import again to rewrite it.", version,
                                             common::SCHEMA_VERSION));
    }
}

data_structures::game_data db::controller::load_game_data(const common::sqlite_database& database) {
    const std::map<int, std::map<int, int>> piece_skills = read_skills_by_owner(database, commands::all_armor_piece_skills());
    const std::map<int, std::map<int, int>> decoration_skills = read_skills_by_owner(database, commands::all_decoration_skills());

    std::vector<data_structures::armor_piece_record> pieces;
    common::sqlite_statement piece_query = database.prepare(commands::all_armor_pieces());
    while (piece_query.step()) {
        const int id = piece_query.column_int(0);
        auto piece = std::make_shared<data_structures::armor_piece>(id, piece_query.column_int(1), piece_query.column_text(2), piece_query.column_int(3), piece_query.column_int(4),
                                                                    piece_query.column_int(5), piece_query.column_int(6), piece_query.column_int(7), piece_query.column_int(8),
                                                                    piece_query.column_int(9), skills_of(piece_skills, id));
        pieces.emplace_back(std::move(piece), piece_query.column_int(10) != 0, piece_query.column_int(11) != 0, piece_query.column_int(12) != 0, piece_query.column_int(13) != 0,
                            piece_query.column_int(14));
    }

    std::vector<data_structures::decoration> decorations;
    common::sqlite_statement decoration_query = database.prepare(commands::all_decorations());
    while (decoration_query.step()) {
        const int id = decoration_query.column_int(0);
        decorations.emplace_back(data_structures::decoration(id, decoration_query.column_text(1), decoration_query.column_int(2), skills_of(decoration_skills, id)));
    }

    return {std::move(pieces), std::move(decorations), read_skills(database)};
}

data_structures::recipe_book db::controller::load_recipe_book(const common::sqlite_database& database) {
    std::map<int, std::string> item_names;
    common::sqlite_statement items = database.prepare(commands::all_items());
    while (items.step()) {
        item_names.emplace(items.column_int(0), items.column_text(1));
    }
    return {std::move(item_names), read_recipes(database, commands::all_armor_piece_recipes()), read_recipes(database, commands::all_decoration_recipes())};
}

namespace {
    void check_felyne_stage(const int stage) {
        if (stage < 0 || stage > db::controller::highest_felyne_stage) {
            throw std::invalid_argument(std::format("The Felyne has no stage {}, only 0 to {}", stage, db::controller::highest_felyne_stage));
        }
    }
}

namespace {
    // bows and both bowguns are ranged, the other classes blade weapons, a number outside them is unknown
    bool fits_kind(const bool ranged, const int number) {
        using data_structures::weapon_class;
        if (number < std::to_underlying(weapon_class::great_sword) || number > std::to_underlying(weapon_class::bow)) {
            return false;
        }
        const auto kind = static_cast<weapon_class>(number);
        return ranged == (kind == weapon_class::heavy_bowgun || kind == weapon_class::light_bowgun || kind == weapon_class::bow);
    }
}

data_structures::weapon_tree db::controller::load_weapon_tree(const common::sqlite_database& database, const int felyne_stage) {
    check_felyne_stage(felyne_stage);
    std::vector<data_structures::weapon> weapons;
    common::sqlite_statement weapon_rows = database.prepare(commands::all_weapons());
    while (weapon_rows.step()) {
        const int weapon_class = weapon_rows.column_int(5);
        if (!fits_kind(weapon_rows.column_int(2) != 0, weapon_class)) {
            throw std::runtime_error(std::format("Weapon {} has the class {}, which is unknown or of the other kind", weapon_rows.column_text(1), weapon_class));
        }
        weapons.emplace_back(weapon_rows.column_int(0), weapon_rows.column_text(1), weapon_rows.column_int(2) != 0,
                             static_cast<std::uint32_t>(weapon_rows.column_int(3)), weapon_rows.column_int(4), static_cast<data_structures::weapon_class>(weapon_class));
    }

    std::vector<std::pair<int, int>> upgrades;
    common::sqlite_statement upgrade_rows = database.prepare(commands::all_weapon_upgrades());
    while (upgrade_rows.step()) {
        upgrades.emplace_back(upgrade_rows.column_int(0), upgrade_rows.column_int(1));
    }

    const std::map<std::string, data_structures::step_kind> kinds = {
        {"forge", data_structures::step_kind::forge}, {"ticket", data_structures::step_kind::ticket}, {"upgrade", data_structures::step_kind::upgrade}};
    std::map<std::pair<int, data_structures::step_kind>, std::vector<data_structures::material_amount>> materials;
    common::sqlite_statement material_rows = database.prepare(commands::all_weapon_materials());
    while (material_rows.step()) {
        const std::string kind = material_rows.column_text(1);
        const auto found = kinds.find(kind);
        if (found == kinds.end()) {
            throw std::runtime_error("Unknown kind of weapon materials: " + kind);
        }
        materials[{material_rows.column_int(0), found->second}].emplace_back(material_rows.column_int(2), material_rows.column_text(3), material_rows.column_int(4));
    }
    std::set<int> felyne;
    common::sqlite_statement felyne_rows = database.prepare(commands::all_felyne_weapons());
    while (felyne_rows.step()) {
        if (felyne_rows.column_int(1) == felyne_stage) {
            felyne.insert(felyne_rows.column_int(0));
        }
    }
    std::vector<data_structures::weapon_draw> draws;
    common::sqlite_statement draw_rows = database.prepare(commands::all_weapon_draws());
    while (draw_rows.step()) {
        draws.emplace_back(draw_rows.column_int(0), data_structures::material_amount(draw_rows.column_int(1), draw_rows.column_text(2), draw_rows.column_int(3)),
                           draw_rows.column_int(4));
    }
    return {std::move(weapons), upgrades, std::move(materials), std::move(felyne), draws};
}

data_structures::armor_costs db::controller::load_armor_costs(const common::sqlite_database& database, const bool female, const int felyne_stage) {
    check_felyne_stage(felyne_stage);
    using data_structures::material_amount;
    using data_structures::step_kind;
    std::vector<data_structures::armor_price> prices;
    common::sqlite_statement price_rows = database.prepare(commands::all_armor_prices());
    while (price_rows.step()) {
        prices.emplace_back(price_rows.column_int(0), price_rows.column_text(1), static_cast<std::uint32_t>(price_rows.column_int(2)), price_rows.column_int(3));
    }

    std::map<std::tuple<int, step_kind, int>, std::vector<material_amount>> recipes;
    common::sqlite_statement recipe_rows = database.prepare(commands::all_armor_piece_amounts());
    // VARIANT counts every recipe of a piece, the core numbers them from 0 within forge and within ticket
    std::map<std::tuple<int, step_kind, int>, int> numbered;
    std::map<std::pair<int, step_kind>, int> next_number;
    while (recipe_rows.step()) {
        const int piece = recipe_rows.column_int(0);
        const step_kind kind = recipe_rows.column_int(1) != 0 ? step_kind::ticket : step_kind::forge;
        const auto [number, added] = numbered.try_emplace({piece, kind, recipe_rows.column_int(2)}, next_number[{piece, kind}]);
        if (added) {
            next_number[{piece, kind}]++;
        }
        recipes[{piece, kind, number->second}].emplace_back(recipe_rows.column_int(3), recipe_rows.column_text(4), recipe_rows.column_int(5));
    }

    std::map<int, std::vector<data_structures::armor_upgrade_step>> upgrades;
    common::sqlite_statement upgrade_rows = database.prepare(commands::all_armor_upgrades());
    while (upgrade_rows.step()) {
        upgrades[upgrade_rows.column_int(0)].emplace_back(upgrade_rows.column_int(1), static_cast<std::uint32_t>(upgrade_rows.column_int(2)),
                                                          material_amount(upgrade_rows.column_int(3), upgrade_rows.column_text(4), upgrade_rows.column_int(5)),
                                                          upgrade_rows.column_int(6) != 0);
    }

    std::set<int> felyne;
    common::sqlite_statement felyne_rows = database.prepare(commands::all_felyne_armor());
    while (felyne_rows.step()) {
        if ((felyne_rows.column_int(1) != 0) == female && felyne_rows.column_int(2) == felyne_stage) {
            felyne.insert(felyne_rows.column_int(0));
        }
    }
    return {std::move(prices), std::move(recipes), std::move(upgrades), std::move(felyne)};
}

data_structures::decoration_costs db::controller::load_decoration_costs(const common::sqlite_database& database) {
    std::map<int, std::string> names;
    std::map<int, std::uint32_t> prices;
    common::sqlite_statement price_rows = database.prepare(commands::all_decoration_prices());
    while (price_rows.step()) {
        names.emplace(price_rows.column_int(0), price_rows.column_text(1));
        prices.emplace(price_rows.column_int(0), static_cast<std::uint32_t>(price_rows.column_int(2)));
    }
    std::map<std::pair<int, int>, std::vector<data_structures::material_amount>> recipes;
    common::sqlite_statement recipe_rows = database.prepare(commands::all_decoration_amounts());
    while (recipe_rows.step()) {
        recipes[{recipe_rows.column_int(0), recipe_rows.column_int(1)}].emplace_back(recipe_rows.column_int(2), recipe_rows.column_text(3), recipe_rows.column_int(4));
    }
    return {std::move(names), std::move(prices), std::move(recipes)};
}

std::optional<data_structures::felyne_quest> db::controller::load_felyne_quest(const common::sqlite_database& database, const int felyne_stage) {
    check_felyne_stage(felyne_stage);
    if (felyne_stage == 0) {
        return std::nullopt;
    }
    const int id = common::FELYNE_STAGE_QUESTS.at(static_cast<std::size_t>(felyne_stage - 1));
    common::sqlite_statement query = database.prepare(commands::quest_name());
    query.bind(1, id);
    if (!query.step()) {
        throw std::runtime_error(std::format("The database has no quest {}, which opens stage {} of the Felyne", id, felyne_stage));
    }
    return data_structures::felyne_quest(id, query.column_text(0));
}

std::vector<std::string> db::controller::load_default_excluded_pieces(const common::sqlite_database& database) {
    common::sqlite_statement query = database.prepare(commands::default_excluded_pieces());
    std::vector<std::string> names;
    while (query.step()) {
        names.push_back(query.column_text(0));
    }
    return names;
}
