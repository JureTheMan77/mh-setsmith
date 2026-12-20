#include "loaded_game.h"

#include <algorithm>
#include <utility>

#include "common/sqlite_database.h"
#include "common/sqlite_statement.h"
#include "db/controller.h"

namespace user_data {
    loaded_game::loaded_game(data_structures::game_data data, data_structures::recipe_book recipes, data_structures::weapon_tree weapons,
                             data_structures::armor_costs male_armor_costs, data_structures::armor_costs female_armor_costs,
                             data_structures::decoration_costs decoration_costs, std::vector<std::string> default_excluded_pieces)
        : data(std::move(data)), recipes(std::move(recipes)), weapons(std::move(weapons)), male_armor_costs(std::move(male_armor_costs)),
          female_armor_costs(std::move(female_armor_costs)), decoration_costs(std::move(decoration_costs)), default_excluded_pieces(std::move(default_excluded_pieces)) {
        for (const data_structures::decoration& decoration : this->data.get_decorations()) {
            decoration_lookup.emplace(decoration.get_id(), decoration);
        }
        for (const data_structures::armor_piece_record& record : this->data.get_armor_pieces()) {
            rarities.emplace(record.get_piece()->get_id(), record.get_rarity());
        }
    }

    loaded_game loaded_game::load(const std::filesystem::path& file) {
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        db::controller::require_current_schema(database);
        // the weapons the window offers by name, the Felyne's stage does not matter there
        loaded_game out(db::controller::load_game_data(database), db::controller::load_recipe_book(database),
                        db::controller::load_weapon_tree(database, db::controller::highest_felyne_stage),
                        db::controller::load_armor_costs(database, false, db::controller::highest_felyne_stage),
                        db::controller::load_armor_costs(database, true, db::controller::highest_felyne_stage), db::controller::load_decoration_costs(database),
                        db::controller::load_default_excluded_pieces(database));
        common::sqlite_statement icons = database.prepare("SELECT NAME, SIZE, WIDTH, HEIGHT, PIXELS FROM ICONS ORDER BY NAME, SIZE");
        while (icons.step()) {
            out.icons.emplace_back(icons.column_text(0), icons.column_int(1), icons.column_int(2), icons.column_int(3), icons.column_blob(4));
        }
        common::sqlite_statement colours = database.prepare("SELECT ID, COLOR FROM DECORATIONS");
        while (colours.step()) {
            out.decoration_colours.emplace(colours.column_int(0), colours.column_int(1));
        }
        common::sqlite_statement weapons = database.prepare("SELECT ID, RARITY FROM WEAPON");
        while (weapons.step()) {
            out.weapon_rarities.emplace(weapons.column_int(0), weapons.column_int(1));
        }
        common::sqlite_statement cipher = database.prepare("SELECT DECODE_TABLE, SEED_DEFAULT_LOW, SEED_DEFAULT_HIGH, MULTIPLIER_LOW, MODULUS_LOW, MULTIPLIER_HIGH, MODULUS_HIGH,"
                                                           " (SELECT PSP_KEY FROM SAVE_KEYS WHERE REGION = 'japan'), (SELECT SALT FROM SAVE_KEYS WHERE REGION = 'japan'),"
                                                           " (SELECT PSP_KEY FROM SAVE_KEYS WHERE REGION = 'western'), (SELECT SALT FROM SAVE_KEYS WHERE REGION = 'western') FROM SAVE_CIPHER");
        if (cipher.step()) {
            out.save_cipher = save_cipher_data(cipher.column_blob(0), cipher.column_int(1), cipher.column_int(2), cipher.column_int(3), cipher.column_int(4), cipher.column_int(5),
                                               cipher.column_int(6), cipher.column_blob(7), cipher.column_blob(8), cipher.column_blob(9), cipher.column_blob(10));
        }
        common::sqlite_statement items = database.prepare("SELECT ID, NAME, ICON, COLOR FROM ITEM");
        while (items.step()) {
            out.item_names.emplace(items.column_int(0), items.column_text(1));
            out.item_looks.emplace(items.column_int(0), std::make_pair(items.column_int(2), items.column_int(3)));
        }
        common::sqlite_statement materials = database.prepare(
            "SELECT ITEM.ID, ITEM.NAME, ITEM.ICON, ITEM.COLOR, COUNT(*) FROM ITEM"
            " JOIN (SELECT ITEM_ID FROM ARMOR_PIECE_MATERIALS UNION ALL SELECT ITEM_ID FROM DECORATION_MATERIALS"
            " UNION ALL SELECT ITEM_ID FROM WEAPON_MATERIALS UNION ALL SELECT ITEM_ID FROM ARMOR_UPGRADES) USED ON USED.ITEM_ID = ITEM.ID"
            " GROUP BY ITEM.ID ORDER BY ITEM.ID");
        while (materials.step()) {
            out.materials.emplace_back(materials.column_int(0), materials.column_text(1), materials.column_int(2), materials.column_int(3), materials.column_int(4));
        }
        common::sqlite_statement pieces = database.prepare("SELECT TYPE, GAME_INDEX, ARMOR_PIECE_ID FROM ARMOR_GAME_INDEXES");
        while (pieces.step()) {
            out.pieces_by_game_index.emplace(std::make_pair(pieces.column_int(0), pieces.column_int(1)), pieces.column_int(2));
            const auto [lowest, added] = out.piece_game_indexes.try_emplace(pieces.column_int(2), pieces.column_int(1));
            lowest->second = std::min(lowest->second, pieces.column_int(1));
        }
        common::sqlite_statement levels = database.prepare("SELECT ARMOR_PIECE_ID, MAX(LEVEL) FROM ARMOR_UPGRADES GROUP BY ARMOR_PIECE_ID");
        while (levels.step()) {
            out.highest_levels.emplace(levels.column_int(0), levels.column_int(1));
        }
        common::sqlite_statement weapon_indexes = database.prepare("SELECT RANGED, GAME_INDEX, ID FROM WEAPON");
        while (weapon_indexes.step()) {
            out.weapons_by_game_index.emplace(std::make_pair(weapon_indexes.column_int(0) != 0, weapon_indexes.column_int(1)), weapon_indexes.column_int(2));
            out.weapon_game_indexes.emplace(weapon_indexes.column_int(2), weapon_indexes.column_int(1));
        }
        return out;
    }

    int loaded_game::rarity_of(const int piece_id) const {
        const auto found = rarities.find(piece_id);
        return found != rarities.end() ? found->second : 0;
    }

    std::optional<int> loaded_game::decoration_colour_of(const int decoration_id) const {
        const auto found = decoration_colours.find(decoration_id);
        return found != decoration_colours.end() ? std::optional<int>(found->second) : std::nullopt;
    }

    int loaded_game::weapon_rarity_of(const int weapon_id) const {
        const auto found = weapon_rarities.find(weapon_id);
        return found != weapon_rarities.end() ? found->second : 0;
    }

    std::optional<int> loaded_game::piece_of_game_index(const int type, const int game_index) const {
        const auto found = pieces_by_game_index.find({type, game_index});
        return found != pieces_by_game_index.end() ? std::optional<int>(found->second) : std::nullopt;
    }

    std::optional<int> loaded_game::weapon_of_game_index(const bool ranged, const int game_index) const {
        const auto found = weapons_by_game_index.find({ranged, game_index});
        return found != weapons_by_game_index.end() ? std::optional<int>(found->second) : std::nullopt;
    }

    std::optional<int> loaded_game::piece_game_index(const int piece_id) const {
        const auto found = piece_game_indexes.find(piece_id);
        return found != piece_game_indexes.end() ? std::optional<int>(found->second) : std::nullopt;
    }

    std::optional<int> loaded_game::weapon_game_index(const int weapon_id) const {
        const auto found = weapon_game_indexes.find(weapon_id);
        return found != weapon_game_indexes.end() ? std::optional<int>(found->second) : std::nullopt;
    }

    int loaded_game::highest_level_of(const int piece_id) const {
        const auto found = highest_levels.find(piece_id);
        return found != highest_levels.end() ? found->second : 0;
    }

    std::optional<std::string> loaded_game::item_name(const int item_id) const {
        const auto found = item_names.find(item_id);
        return found != item_names.end() ? std::optional<std::string>(found->second) : std::nullopt;
    }

    std::optional<std::pair<int, int>> loaded_game::item_look(const int item_id) const {
        const auto found = item_looks.find(item_id);
        return found != item_looks.end() ? std::optional<std::pair<int, int>>(found->second) : std::nullopt;
    }
} // user_data
