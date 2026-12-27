#include "smithy_book.h"

#include <stdexcept>
#include <string>
#include <utility>

#include "common/sqlite_statement.h"

namespace {
    using user_data::gear_kind;
    using user_data::smithy_rule;

    // every material row: gear id, recipe, item id, item name, amount, key, rule, whether it takes a ticket; the gear by name and its recipes in the order of the game
    std::string rows_of(const gear_kind kind) {
        const auto query = [](const std::string& table, const std::string& id, const std::string& recipe, const std::string& ticket, const std::string& gear) {
            return "SELECT M." + id + ", M." + recipe + ", M.ITEM_ID, I.NAME, M.AMOUNT, M.KEY_MATERIAL, M.RULE, " + ticket + " FROM " + table + " M JOIN ITEM I ON I.ID = M.ITEM_ID JOIN " + gear +
                   " G ON G.ID = M." + id + " WHERE M.RULE IS NOT NULL ORDER BY G.NAME, G.ID, M." + recipe + ", M.ID";
        };
        switch (kind) {
            case gear_kind::piece: return query("ARMOR_PIECE_MATERIALS", "ARMOR_PIECE_ID", "VARIANT", "M.UPGRADE", "ARMOR_PIECES");
            case gear_kind::weapon: return query("WEAPON_MATERIALS", "WEAPON_ID", "KIND", "M.KIND = 'ticket'", "WEAPON");
            case gear_kind::decoration: return query("DECORATION_MATERIALS", "DECORATION_ID", "VARIANT", "0", "DECORATIONS");
        }
        throw std::logic_error("gear of no kind");
    }

    smithy_rule rule_of(const std::string& text) {
        if (text == "keys") {
            return smithy_rule::keys;
        }
        if (text == "always") {
            return smithy_rule::always;
        }
        if (text == "last_quest") {
            return smithy_rule::last_quest;
        }
        throw std::runtime_error("The game data holds the unknown recipe rule " + text);
    }

    std::map<int, std::optional<user_data::weapon_upgrade_recipe>> load_upgrades(const common::sqlite_database& database) {
        std::map<int, std::vector<int>> from;
        common::sqlite_statement paths = database.prepare("SELECT TO_ID, FROM_ID FROM WEAPON_UPGRADE ORDER BY ID");
        while (paths.step()) {
            from[paths.column_int(0)].push_back(paths.column_int(1));
        }
        std::map<int, std::vector<data_structures::material_amount>> materials;
        common::sqlite_statement rows = database.prepare("SELECT M.WEAPON_ID, M.ITEM_ID, I.NAME, M.AMOUNT FROM WEAPON_MATERIALS M JOIN ITEM I ON I.ID = M.ITEM_ID WHERE M.KIND = 'upgrade' ORDER BY M.ID");
        while (rows.step()) {
            materials[rows.column_int(0)].emplace_back(rows.column_int(1), rows.column_text(2), rows.column_int(3));
        }
        std::map<int, std::optional<user_data::weapon_upgrade_recipe>> out;
        for (auto& [weapon, weapons] : from) {
            out.emplace(weapon, user_data::weapon_upgrade_recipe(std::move(weapons), std::move(materials[weapon])));
        }
        return out;
    }

    std::map<int, user_data::material_uses> load_uses(const common::sqlite_database& database) {
        std::map<int, user_data::material_uses> out;
        common::sqlite_statement rows = database.prepare("SELECT ID, (SELECT COUNT(DISTINCT WEAPON_ID) FROM WEAPON_MATERIALS WHERE ITEM_ID = ITEM.ID),"
                                                         " (SELECT COUNT(DISTINCT ARMOR_PIECE_ID) FROM ARMOR_PIECE_MATERIALS WHERE ITEM_ID = ITEM.ID),"
                                                         " (SELECT COUNT(DISTINCT DECORATION_ID) FROM DECORATION_MATERIALS WHERE ITEM_ID = ITEM.ID),"
                                                         " ID IN (SELECT ITEM_ID FROM ARMOR_UPGRADES) FROM ITEM");
        while (rows.step()) {
            out.emplace(rows.column_int(0), user_data::material_uses(rows.column_int(1), rows.column_int(2), rows.column_int(3), rows.column_int(4) != 0));
        }
        return out;
    }
}

user_data::smithy_book user_data::smithy_book::load(const common::sqlite_database& database) {
    smithy_book out;
    for (const gear_kind kind : {gear_kind::piece, gear_kind::weapon, gear_kind::decoration}) {
        common::sqlite_statement rows = database.prepare(rows_of(kind));
        bool more = rows.step();
        while (more) {
            const gear_ref gear(kind, rows.column_int(0));
            const std::string recipe = rows.column_text(1);
            const smithy_rule rule = rule_of(rows.column_text(6));
            const data_structures::step_kind way = rows.column_int(7) != 0 ? data_structures::step_kind::ticket : data_structures::step_kind::forge;
            std::vector<data_structures::material_amount> materials;
            std::vector<int> keys;
            while (more && rows.column_int(0) == gear.get_id() && rows.column_text(1) == recipe) {
                const int item = rows.column_int(2);
                materials.emplace_back(item, rows.column_text(3), rows.column_int(4));
                if (rows.column_int(5) != 0) {
                    keys.push_back(item);
                    // the rows of one gear follow each other, so a second recipe finds it at the end
                    if (std::vector<gear_ref>& known = out.gear_by_key[item]; known.empty() || known.back() != gear) {
                        known.push_back(gear);
                    }
                }
                more = rows.step();
            }
            out.recipes[gear].emplace_back(std::move(materials), std::move(keys), rule, way);
        }
    }
    out.upgrades = load_upgrades(database);
    out.uses = load_uses(database);
    return out;
}

const std::vector<user_data::smithy_recipe>& user_data::smithy_book::recipes_of(const gear_ref& gear) const {
    static const std::vector<smithy_recipe> none;
    const auto found = recipes.find(gear);
    return found != recipes.end() ? found->second : none;
}

const std::vector<user_data::gear_ref>& user_data::smithy_book::key_for(const int item_id) const {
    static const std::vector<gear_ref> none;
    const auto found = gear_by_key.find(item_id);
    return found != gear_by_key.end() ? found->second : none;
}

const std::optional<user_data::weapon_upgrade_recipe>& user_data::smithy_book::upgrade_to(const int weapon_id) const {
    static const std::optional<weapon_upgrade_recipe> none;
    const auto found = upgrades.find(weapon_id);
    return found != upgrades.end() ? found->second : none;
}

user_data::material_uses user_data::smithy_book::uses_of(const int item_id) const {
    const auto found = uses.find(item_id);
    return found != uses.end() ? found->second : material_uses();
}
