#include "smithy_book.h"

#include <stdexcept>
#include <string>
#include <utility>

#include "common/sqlite_statement.h"

namespace {
    using user_data::gear_kind;
    using user_data::smithy_rule;

    // every material row: gear id, recipe, item id, item name, amount, key, rule; the gear by name and its recipes in the order of the game
    std::string rows_of(const gear_kind kind) {
        const auto query = [](const std::string& table, const std::string& id, const std::string& recipe, const std::string& gear) {
            return "SELECT M." + id + ", M." + recipe + ", M.ITEM_ID, I.NAME, M.AMOUNT, M.KEY_MATERIAL, M.RULE FROM " + table + " M JOIN ITEM I ON I.ID = M.ITEM_ID JOIN " + gear +
                   " G ON G.ID = M." + id + " WHERE M.RULE IS NOT NULL ORDER BY G.NAME, G.ID, M." + recipe + ", M.ID";
        };
        switch (kind) {
            case gear_kind::piece: return query("ARMOR_PIECE_MATERIALS", "ARMOR_PIECE_ID", "VARIANT", "ARMOR_PIECES");
            case gear_kind::weapon: return query("WEAPON_MATERIALS", "WEAPON_ID", "KIND", "WEAPON");
            case gear_kind::decoration: return query("DECORATION_MATERIALS", "DECORATION_ID", "VARIANT", "DECORATIONS");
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
            out.recipes[gear].emplace_back(std::move(materials), std::move(keys), rule);
        }
    }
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
