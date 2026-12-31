#include "loaded_game.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "attribute_name.h"
#include "common/sqlite_database.h"
#include "common/sqlite_statement.h"
#include "damage/fight_rows.h"
#include "db/controller.h"

namespace user_data {
    namespace {
        // the weapons in the order of the item box
        constexpr std::array BOX_CLASSES = {
            data_structures::weapon_class::great_sword, data_structures::weapon_class::long_sword, data_structures::weapon_class::hammer, data_structures::weapon_class::hunting_horn,
            data_structures::weapon_class::lance, data_structures::weapon_class::gunlance, data_structures::weapon_class::sword_and_shield, data_structures::weapon_class::dual_blades,
            data_structures::weapon_class::light_bowgun, data_structures::weapon_class::heavy_bowgun, data_structures::weapon_class::bow};
        // above every place within a type or class, which is 16 bits
        constexpr long GROUP = 0x10000;

        std::map<int, weapon_stats> load_weapon_stats(const common::sqlite_database& database) {
            std::map<int, std::vector<attribute_value>> attributes;
            common::sqlite_statement attribute_rows = database.prepare("SELECT WEAPON_ID, KIND, VALUE FROM WEAPON_ATTRIBUTES ORDER BY WEAPON_ID, POSITION");
            while (attribute_rows.step()) {
                attributes[attribute_rows.column_int(0)].emplace_back(attribute_named(attribute_rows.column_text(1)), attribute_rows.column_int(2));
            }
            std::map<int, weapon_sharpness> sharpness;
            common::sqlite_statement sharpness_rows = database.prepare("SELECT WEAPON_ID, LEVEL, RED, ORANGE, YELLOW, GREEN, BLUE, WHITE, PURPLE FROM WEAPON_SHARPNESS");
            while (sharpness_rows.step()) {
                std::array<int, 7> bounds{};
                for (std::size_t colour = 0; colour < bounds.size(); colour++) {
                    bounds.at(colour) = sharpness_rows.column_int(static_cast<int>(colour) + 2);
                }
                sharpness.emplace(sharpness_rows.column_int(0), weapon_sharpness(sharpness_rows.column_int(1), bounds));
            }
            std::map<int, std::vector<loaded_ammo>> ammo;
            common::sqlite_statement ammo_rows = database.prepare("SELECT a.WEAPON_ID, a.AMMO_ID, a.CLIP, r.SHOTS, r.FACTOR, r.PACE, a.FROM_SKILL FROM WEAPON_AMMO a"
                                                                  " LEFT JOIN WEAPON_RAPID r ON r.WEAPON_ID = a.WEAPON_ID AND r.AMMO_ID = a.AMMO_ID ORDER BY a.WEAPON_ID, a.AMMO_ID");
            while (ammo_rows.step()) {
                ammo[ammo_rows.column_int(0)].emplace_back(ammo_rows.column_int(1), ammo_rows.column_int(2),
                                                           ammo_rows.column_is_null(3) ? std::nullopt : std::optional(rapid_fire(ammo_rows.column_int(3), ammo_rows.column_double(4), ammo_rows.column_int(5))),
                                                           ammo_rows.column_int(6) != 0);
            }
            std::map<int, bowgun_stats> bowguns;
            common::sqlite_statement bowgun_rows = database.prepare("SELECT WEAPON_ID, RELOAD, RECOIL, STAGE_1, STAGE_2, STAGE_3, STAGE_4, STAGE_5, SHOT_SPEED, SHOT_REACH, SHOT_SPREAD, SHOT_FALL, SHOT_SWAY FROM WEAPON_BOWGUNS");
            while (bowgun_rows.step()) {
                std::array<int, 5> stages{};
                for (std::size_t stage = 0; stage < stages.size(); stage++) {
                    stages.at(stage) = bowgun_rows.column_int(static_cast<int>(stage) + 3);
                }
                bowguns.emplace(bowgun_rows.column_int(0), bowgun_stats(bowgun_rows.column_int(1), bowgun_rows.column_int(2), stages, std::move(ammo[bowgun_rows.column_int(0)]), bowgun_rows.column_double(8), bowgun_rows.column_double(9), bowgun_rows.column_double(10), bowgun_rows.column_double(11), bowgun_rows.column_double(12)));
            }
            std::map<int, std::vector<bow_shot>> shots;
            common::sqlite_statement shot_rows = database.prepare("SELECT WEAPON_ID, KIND, EXTRA FROM WEAPON_SHOTS ORDER BY WEAPON_ID, LEVEL");
            while (shot_rows.step()) {
                shots[shot_rows.column_int(0)].emplace_back(shot_rows.column_int(1), shot_rows.column_int(2) != 0);
            }
            std::map<int, weapon_shells> shells;
            common::sqlite_statement shell_rows = database.prepare("SELECT w.WEAPON_ID, w.ROW_ID % 3, w.ROW_ID / 3 + 1, s.POWER, s.FIRE, f.POWER, f.FIRE FROM WEAPON_SHELLS w"
                                                                   " JOIN SHELL s ON s.ROW_ID = w.ROW_ID JOIN WYVERN_FIRE f ON f.ROW_ID = w.ROW_ID / 3");
            while (shell_rows.step()) {
                shells.emplace(shell_rows.column_int(0), weapon_shells(shell_rows.column_int(1), shell_rows.column_int(2), shell_rows.column_int(3), shell_rows.column_int(4), shell_rows.column_int(5), shell_rows.column_int(6)));
            }
            std::map<int, std::vector<int>> notes;
            common::sqlite_statement note_rows = database.prepare("SELECT WEAPON_ID, NOTE_ID FROM WEAPON_NOTES ORDER BY WEAPON_ID, POSITION");
            while (note_rows.step()) {
                notes[note_rows.column_int(0)].push_back(note_rows.column_int(1));
            }

            std::map<int, std::map<coating_kind, bool>> coatings;
            common::sqlite_statement coating_rows = database.prepare("SELECT WEAPON_ID, KIND, IMPROVED FROM WEAPON_COATING");
            while (coating_rows.step()) {
                coatings[coating_rows.column_int(0)].emplace(coating_named(coating_rows.column_text(1)), coating_rows.column_int(2) != 0);
            }

            const auto optional_of = [](const auto& found, const int id) {
                const auto one = found.find(id);
                return one != found.end() ? std::optional(one->second) : std::nullopt;
            };
            std::map<int, weapon_stats> out;
            common::sqlite_statement rows = database.prepare("SELECT ID, CLASS, ATTACK, ATTACK_FACTOR, DEFENCE, AFFINITY FROM WEAPON");
            while (rows.step()) {
                const int id = rows.column_int(0);
                out.emplace(id, weapon_stats(static_cast<data_structures::weapon_class>(rows.column_int(1)), rows.column_int(2), rows.column_int(3), rows.column_int(4),
                                             rows.column_int(5), std::move(attributes[id]), optional_of(sharpness, id), optional_of(bowguns, id), std::move(shots[id]), optional_of(shells, id), std::move(notes[id]), bow_coatings(std::move(coatings[id]))));
            }
            return out;
        }
    }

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
        common::sqlite_database database = common::sqlite_database::open_read_only(file);
        // everything of one moment, the fights of a monster may be written meanwhile
        database.execute("BEGIN");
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
        out.weapon_properties = load_weapon_stats(database);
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
            " UNION ALL SELECT ITEM_ID FROM WEAPON_MATERIALS UNION ALL SELECT ITEM_ID FROM ARMOR_UPGRADES"
            " UNION ALL SELECT DISTINCT ITEM_ID FROM WEAPON_DRAWS) USED ON USED.ITEM_ID = ITEM.ID"
            " GROUP BY ITEM.ID ORDER BY ITEM.ID");
        while (materials.step()) {
            out.materials.emplace_back(materials.column_int(0), materials.column_text(1), materials.column_int(2), materials.column_int(3), materials.column_int(4));
        }
        common::sqlite_statement pieces = database.prepare("SELECT TYPE, GAME_INDEX, ARMOR_PIECE_ID, BOX_ORDER FROM ARMOR_GAME_INDEXES ORDER BY TYPE, GAME_INDEX");
        while (pieces.step()) {
            out.pieces_by_game_index.emplace(std::make_pair(pieces.column_int(0), pieces.column_int(1)), pieces.column_int(2));
            // of a merged piece its first record counts
            out.piece_game_indexes.try_emplace(pieces.column_int(2), pieces.column_int(1));
            out.piece_orders.try_emplace(pieces.column_int(2), pieces.column_int(0) * GROUP + pieces.column_int(3));
        }
        common::sqlite_statement levels = database.prepare("SELECT ARMOR_PIECE_ID, MAX(LEVEL) FROM ARMOR_UPGRADES GROUP BY ARMOR_PIECE_ID");
        while (levels.step()) {
            out.highest_levels.emplace(levels.column_int(0), levels.column_int(1));
        }
        common::sqlite_statement weapon_indexes = database.prepare("SELECT RANGED, GAME_INDEX, ID, CLASS, BOX_ORDER FROM WEAPON");
        while (weapon_indexes.step()) {
            out.weapons_by_game_index.emplace(std::make_pair(weapon_indexes.column_int(0) != 0, weapon_indexes.column_int(1)), weapon_indexes.column_int(2));
            out.weapon_game_indexes.emplace(weapon_indexes.column_int(2), weapon_indexes.column_int(1));
            const auto group = std::ranges::find(BOX_CLASSES, static_cast<data_structures::weapon_class>(weapon_indexes.column_int(3))) - BOX_CLASSES.begin();
            out.weapon_orders.emplace(weapon_indexes.column_int(2), group * GROUP + weapon_indexes.column_int(4));
        }
        out.smithy = smithy_book::load(database);
        out.combinations = item_combinations::load(database);
        out.descriptions = description_book::load(database);
        common::sqlite_statement stages = database.prepare("SELECT ARMOR_PIECE_ID, FEMALE, MIN(STAGE) FROM FELYNE_ARMOR GROUP BY ARMOR_PIECE_ID, FEMALE");
        while (stages.step()) {
            out.felyne_stages.emplace(std::make_pair(stages.column_int(0), stages.column_int(1) != 0), stages.column_int(2));
        }
        common::sqlite_statement quests = database.prepare("SELECT ID, NAME FROM QUESTS");
        while (quests.step()) {
            out.quest_names.emplace(quests.column_int(0), quests.column_text(1));
        }
        common::sqlite_statement notes = database.prepare("SELECT ID, COLOUR FROM NOTE");
        while (notes.step()) {
            out.note_colours.emplace(notes.column_int(0), notes.column_int(1));
        }
        out.moves = read_move_book(database);
        out.monsters = std::make_shared<const monster_list>(monster_list::read(database));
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

    int loaded_game::weapon_defence_of(const std::optional<int> weapon_id) const {
        const auto found = weapon_id ? weapon_properties.find(*weapon_id) : weapon_properties.end();
        return found != weapon_properties.end() ? found->second.get_defence() : 0;
    }

    int loaded_game::defence_beside_armor(const std::optional<int> weapon_id) const {
        return HUNTER_DEFENCE + weapon_defence_of(weapon_id);
    }

    int loaded_game::defence_beside_armor(const std::string& weapon_name) const {
        const std::optional<data_structures::weapon> named = weapon_name.empty() ? std::nullopt : weapons.find(weapon_name);
        return defence_beside_armor(named ? std::optional<int>(named->get_id()) : std::nullopt);
    }

    const weapon_stats& loaded_game::weapon_stats_of(const int weapon_id) const {
        const auto found = weapon_properties.find(weapon_id);
        if (found == weapon_properties.end()) {
            throw std::out_of_range(std::format("The game data has no weapon {}", weapon_id));
        }
        return found->second;
    }

    std::optional<int> loaded_game::piece_of_game_index(const int type, const int game_index) const {
        const auto found = pieces_by_game_index.find({type, game_index});
        return found != pieces_by_game_index.end() ? std::optional<int>(found->second) : std::nullopt;
    }

    std::optional<int> loaded_game::weapon_of_game_index(const bool ranged, const int game_index) const {
        const auto found = weapons_by_game_index.find({ranged, game_index});
        return found != weapons_by_game_index.end() ? std::optional<int>(found->second) : std::nullopt;
    }

    std::optional<long> loaded_game::piece_order(const int piece_id) const {
        const auto found = piece_orders.find(piece_id);
        return found != piece_orders.end() ? std::optional(found->second) : std::nullopt;
    }

    std::optional<long> loaded_game::weapon_order(const int weapon_id) const {
        const auto found = weapon_orders.find(weapon_id);
        return found != weapon_orders.end() ? std::optional(found->second) : std::nullopt;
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

    std::optional<int> loaded_game::find_item(const std::string& name) const {
        const auto found = std::ranges::find(item_names, name, &std::pair<const int, std::string>::second);
        return found != item_names.end() ? std::optional(found->first) : std::nullopt;
    }

    std::optional<std::pair<int, int>> loaded_game::item_look(const int item_id) const {
        const auto found = item_looks.find(item_id);
        return found != item_looks.end() ? std::optional<std::pair<int, int>>(found->second) : std::nullopt;
    }

    std::optional<int> loaded_game::felyne_stage_of(const int piece_id, const bool female) const {
        const auto found = felyne_stages.find({piece_id, female});
        return found != felyne_stages.end() ? std::optional<int>(found->second) : std::nullopt;
    }

    std::optional<std::string> loaded_game::quest_name(const int quest_id) const {
        const auto found = quest_names.find(quest_id);
        return found != quest_names.end() ? std::optional<std::string>(found->second) : std::nullopt;
    }
} // user_data
