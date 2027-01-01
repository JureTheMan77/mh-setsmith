#include "game_data.h"
#include "combination_reader.h"
#include "description_reader.h"
#include "clear_bits.h"
#include "event_quests.h"
#include "fight_sources.h"
#include "hunter_moves.h"
#include "loaded_module.h"
#include "carve_reader.h"
#include "creature_reader.h"
#include "map_reader.h"
#include "monster_motion.h"
#include "monster_quests.h"
#include "monster_reader.h"
#include "move_list.h"
#include "move_reader.h"
#include "quest_content.h"
#include "quest_sheet.h"
#include "nest_reader.h"
#include "route_reader.h"
#include "shot_reader.h"
#include "song_reader.h"
#include "weapon_properties.h"

#include <algorithm>
#include <bit>
#include <format>
#include <iterator>
#include <map>
#include <optional>
#include <ranges>
#include <set>
#include <stdexcept>
#include <utility>

#include "../iso/data_bin.h"
#include "../iso/iso_error.h"
#include "../iso/text_archive.h"
#include "../util/bytes.h"

namespace {
    const std::string eboot_path = "/PSP_GAME/SYSDIR/EBOOT.BIN";
    const std::string preload_path = "/FUC/PRELOAD.BIN";

    struct armor_table {
        game::piece_type type;
        size_t base; // offset of the record of the first piece, the empty record sits before it
        size_t section; // field of the text archive that holds the names, the descriptions follow it
        std::uint32_t descriptions; // address of the numbers of the descriptions
    };

    const std::vector<armor_table> armor_tables = {
        {game::piece_type::helmet, 1436984, 8, 0x08997E6C},
        {game::piece_type::plate, 1454424, 10, 0x089981D4},
        {game::piece_type::gauntlets, 1471224, 12, 0x0899851C},
        {game::piece_type::waist, 1487664, 14, 0x08998854},
        {game::piece_type::leggings, 1504024, 16, 0x08998B88},
    };
    constexpr size_t armor_record = 40;

    // seven upgrade classes: the sphere (u16 item, s16 amount) and the price factor and base (two float32)
    constexpr size_t upgrade_sphere_table = 1399224;
    constexpr size_t upgrade_sphere_record = 28;
    constexpr size_t upgrade_factor_table = 1528272;

    constexpr size_t skill_section = 1;
    const std::string skill_anchor = "Torso Inc"; // skill number 1, which is how the array is found
    constexpr int skill_count = 99;
    // the texts for what a quest asks of the hunter, in the section of the skills
    const std::string requirement_anchor = "HR 2 Or Above Only"; // the second one, the first asks for nothing
    // the first of the maps
    const std::string first_map = "Fortress";
    constexpr std::ptrdiff_t requirement_count = 22;
    constexpr int threshold_name_count = 217; // name index 0 is "No Skill" and belongs to no threshold
    constexpr size_t item_section = 2;
    constexpr size_t item_description_section = 3;

    // false is blade weapons and bows, true is bowguns
    constexpr size_t melee_section = 4;
    constexpr size_t ranged_section = 6;
    constexpr std::uint32_t melee_descriptions = 0x089972AC;
    constexpr std::uint32_t ranged_descriptions = 0x08997BA8;
    constexpr size_t melee_stats = 1399420;
    constexpr size_t melee_record = 24;
    constexpr size_t ranged_stats = 1427032;
    constexpr size_t ranged_record = 28;
    // the game record of a ranged weapon starts 16 bytes after the one read here, its u16 at +0 indexes the class table
    constexpr size_t ranged_game_record = 16;
    constexpr size_t weapon_class_table = 1523512;
    // from this index on the game takes the class from another table, the weapons of the game end below it
    constexpr size_t first_index_of_other_class_table = 0x5DD;
    constexpr size_t decoration_table = 1520800;
    constexpr int first_decoration_item = 948;
    constexpr size_t decoration_record = 16;

    constexpr size_t threshold_table = 1774253;
    constexpr size_t threshold_record = 7;
    // one column per possible value, and the value is the column, not a stored number
    const std::vector<int> threshold_columns = {-20, -15, -10, 10, 15, 20};

    // Recipe tables at the addresses the game reads them from (0x08938D14, 0x08946828, 0x0894BB24).
    // A record: u8 kind, u8 rule, u16 piece or item, four pairs of u16 item and u16 amount,
    // four key material marks and a u16 serial. A table ends at kind 0xFF.
    constexpr size_t recipe_record = 26;
    constexpr size_t piece_recipe_table = 1274568;
    constexpr size_t weapon_recipe_table = 1330652;
    constexpr int first_stone_recipe = 1501; // in place of a weapon index
    constexpr size_t decoration_recipe_table = 1351896;
    constexpr size_t most_recipes = 4096;
    // the number in the record, mapped to our piece type ids
    std::optional<game::piece_type> recipe_type(const int kind) {
        switch (kind) {
            case 1: return game::piece_type::helmet;
            case 2: return game::piece_type::plate;
            case 3: return game::piece_type::gauntlets;
            case 4: return game::piece_type::waist;
            case 0: return game::piece_type::leggings;
            default: return std::nullopt;
        }
    }

    // the Felyne beside the smithy: lists in the overlay lobby_task
    constexpr size_t lobby_subfile = 49;
    const std::string lobby_name = "lobby_task.ovl";
    constexpr std::uint32_t lobby_load_address = 0x09A5A580;
    constexpr size_t felyne_weapon_lists = 688224;
    // the subfiles of DATA.BIN that hold quests, one number below the folder of fuc-loadouts
    constexpr size_t first_quest_subfile = 5309;
    constexpr size_t last_quest_subfile = 5321;
    constexpr size_t felyne_male_armor_lists = 688248;
    constexpr size_t felyne_female_armor_lists = 688272;
    constexpr size_t weapon_draw_table = 688312; // 0x09B02638

    // the overlay of a quest: monsters, attacks and shots
    constexpr size_t task_subfile = 50;
    const std::string task_name = "game_task.ovl";
    constexpr std::uint32_t task_load_address = 0x09A5A580;
    // the rest of a quest, the hits among it
    constexpr size_t sub_subfile = 55;
    const std::string sub_name = "game_sub.ovl";
    constexpr std::uint32_t sub_load_address = 0x09C14280;
    constexpr size_t monster_name_section = 1;
    constexpr size_t quest_text_subfile = 4755;
    // the texts of the village, among them the guides
    constexpr size_t village_text_subfile = 4756;
    constexpr size_t village_words_section = 1;
    constexpr size_t village_guides_section = 4;
    const std::string first_trenya_place = "Mountains";
    constexpr size_t quest_text_section = 2;
    constexpr int hunting_horn_class = 8;
    constexpr int gunlance_class = 9;
    constexpr int bow_class = 10;

    constexpr size_t upgrade_record = 28;
    constexpr size_t melee_upgrades = 1356916;
    constexpr size_t ranged_upgrades = 1389116;

    std::vector<std::uint16_t> words(const std::string& binary, const size_t offset, const size_t count) {
        std::vector<std::uint16_t> out;
        out.reserve(count);
        for (size_t index = 0; index < count; index++) {
            out.push_back(bytes::u16(binary, offset + index * 2));
        }
        return out;
    }

    // Four pairs of item and amount. Nothing is returned when the record holds no valid recipe.
    std::optional<game::recipe> material_pairs(const std::vector<std::uint16_t>& record, const size_t start, const size_t item_count) {
        game::recipe out;
        for (size_t step = 0; step < 4; step++) {
            const std::uint16_t item = record.at(start + 2 * step);
            const std::uint16_t amount = record.at(start + 1 + 2 * step);
            if (step == 0 && item == 0) {
                return std::nullopt;
            }
            if (item >= item_count) {
                return std::nullopt;
            }
            // an empty slot has both halves zero, and no recipe asks for more than 99 of anything
            if ((amount == 0) != (item == 0) || amount > 99) {
                return std::nullopt;
            }
            if (item != 0) {
                out.push_back({item, amount});
            }
        }
        return out;
    }

    // The records of one recipe table as 13 words each, word 0 holding kind and rule, word 1 the
    // piece or item and words 2 to 9 the materials.
    std::vector<std::vector<std::uint16_t>> recipe_table(const std::string& binary, const size_t table, const std::string& what) {
        std::vector<std::vector<std::uint16_t>> out;
        for (size_t index = 0;; index++) {
            if (index == most_recipes) {
                throw std::runtime_error(std::format("the {} recipe table has no end within {} records", what, most_recipes));
            }
            const size_t offset = table + index * recipe_record;
            if (bytes::u8(binary, offset) == 0xFF) {
                return out;
            }
            out.push_back(words(binary, offset, 13));
        }
    }

    // the materials of a record of recipe_table, which a valid record always has
    game::recipe recipe_materials(const std::vector<std::uint16_t>& record, const size_t item_count, const std::string& what, const size_t index) {
        std::optional<game::recipe> materials = material_pairs(record, 2, item_count);
        if (!materials) {
            throw std::runtime_error(std::format("the {} recipe {} has no valid materials", what, index));
        }
        return std::move(*materials);
    }

    // the rule of a record of recipe_table, its key materials are marked on the way
    game::recipe_rule recipe_rule_of(const std::vector<std::uint16_t>& record, game::recipe& materials, const std::string& what, const size_t index) {
        try {
            return game::mark_keys(materials, record.at(0) >> 8, {record.at(10) & 0xFF, record.at(10) >> 8, record.at(11) & 0xFF, record.at(11) >> 8});
        }
        catch (const std::runtime_error& error) {
            throw std::runtime_error(std::format("the {} recipe {} {}", what, index, error.what()));
        }
    }

    std::vector<game::skill_points> record_skills(const std::string& binary, const size_t offset) {
        std::vector<game::skill_points> out;
        for (int slot = 0; slot < 5; slot++) {
            const int points = bytes::s8(binary, offset + 19 + slot * 2);
            if (points != 0) {
                out.push_back({bytes::u8(binary, offset + 18 + slot * 2), points});
            }
        }
        return out;
    }

    std::array<game::upgrade_class, 7> read_upgrade_classes(const std::string& binary, const game::data& out) {
        std::array<game::upgrade_class, 7> classes{};
        for (size_t index = 0; index < classes.size(); index++) {
            game::upgrade_class& one = classes.at(index);
            one.factor = std::bit_cast<float>(bytes::u32(binary, upgrade_factor_table + index * 8));
            one.base = std::bit_cast<float>(bytes::u32(binary, upgrade_factor_table + index * 8 + 4));
            one.item_index = bytes::u16(binary, upgrade_sphere_table + index * upgrade_sphere_record);
            one.amount = static_cast<std::int16_t>(bytes::u16(binary, upgrade_sphere_table + index * upgrade_sphere_record + 2));
            if (one.item_index < 1 || static_cast<size_t>(one.item_index) >= out.item_names.size() || one.amount < 1) {
                throw std::runtime_error(std::format("Upgrade class {} needs item {} times {}, which the game does not hold", index, one.item_index, one.amount));
            }
        }
        return classes;
    }

    void read_pieces(const std::string& binary, const game::loaded_module& eboot, const iso::text_archive& archive, game::data& out) {
        const std::array<game::upgrade_class, 7> classes = read_upgrade_classes(binary, out);
        for (const armor_table& table : armor_tables) {
            std::vector<std::string> names = archive.strings(table.section);
            if (names.empty()) {
                throw std::runtime_error("The text archive section of an armor piece type is empty");
            }
            const std::vector<std::string> descriptions = game::gear_descriptions(eboot, table.descriptions, archive.strings(table.section + 1), names.size());
            // the first name is the empty item, which the empty record before the table belongs to
            names.erase(names.begin());
            for (size_t index = 0; index < names.size(); index++) {
                const size_t offset = table.base + index * armor_record;
                game::piece piece;
                piece.type = table.type;
                piece.index = static_cast<int>(index);
                piece.name = names.at(index);
                piece.description = descriptions.at(index + 1);
                piece.defence = bytes::s8(binary, offset + 0);
                piece.fire = bytes::s8(binary, offset + 1);
                piece.water = bytes::s8(binary, offset + 2);
                piece.thunder = bytes::s8(binary, offset + 3);
                piece.dragon = bytes::s8(binary, offset + 4);
                piece.ice = bytes::s8(binary, offset + 5);
                piece.slots = bytes::u8(binary, offset + 6);
                // rarity and the flags are shifted back by one record, see the header of game_data.h
                piece.rarity = bytes::u8(binary, offset - 7) + 1;
                const unsigned char flags = bytes::u8(binary, offset - 8);
                piece.male = (flags & 1) != 0;
                piece.female = (flags & 2) != 0;
                piece.blademaster = (flags & 4) != 0;
                piece.gunner = (flags & 8) != 0;
                piece.skills = record_skills(binary, offset);
                piece.price = bytes::u32(binary, offset - 4);
                piece.box_order = bytes::u16(binary, offset + 16);
                std::array<int, 7> thresholds{};
                for (size_t step = 0; step < thresholds.size(); step++) {
                    thresholds.at(step) = bytes::u8(binary, offset + 8 + step);
                }
                try {
                    piece.upgrades = game::upgrade_steps(piece.price, thresholds, classes);
                }
                catch (const std::invalid_argument& error) {
                    throw std::runtime_error("Armor piece " + piece.name + ": " + error.what());
                }
                out.pieces.push_back(std::move(piece));
            }
        }
    }

    void read_skills_and_thresholds(const std::string& binary, const iso::text_archive& archive, game::data& out) {
        const std::vector<std::string> strings = archive.strings(skill_section);
        size_t anchor = strings.size();
        for (size_t index = 0; index < strings.size(); index++) {
            if (strings.at(index) == skill_anchor) {
                anchor = index;
                break;
            }
        }
        if (anchor == strings.size()) {
            throw std::runtime_error("The text archive holds no skill called " + skill_anchor + ", so the skill array cannot be found");
        }
        // the entry before the first skill is "None", and the threshold names follow the 99 skills
        out.skill_names.assign(1, std::string());
        for (int number = 1; number <= skill_count; number++) {
            out.skill_names.push_back(strings.at(anchor + number - 1));
        }
        const size_t threshold_names_at = anchor + skill_count;
        for (int index = 0; index <= threshold_name_count; index++) {
            out.threshold_names.push_back(strings.at(threshold_names_at + index));
        }

        std::vector<int> used(threshold_name_count + 1, 0);
        for (int skill = 1; skill <= skill_count; skill++) {
            const size_t offset = threshold_table + static_cast<size_t>(skill - 1) * threshold_record;
            const unsigned char first = bytes::u8(binary, offset);
            if (first == 255) {
                throw std::runtime_error(std::format("The skill threshold table ends at skill {}, before all {} skills are covered", skill, skill_count));
            }
            // Torso Inc has no thresholds and carries a zero here, every other skill names itself
            if (first != 0 && first != skill) {
                throw std::runtime_error(std::format("The skill threshold record of skill {} names skill {}, so the table is not where it should be", skill, first));
            }
            // A threshold that is reached keeps standing in every stronger column, so the value of
            // a name is the column closest to zero it appears in: -10 before -15 before -20.
            for (const std::vector<size_t>& order : {std::vector<size_t>{2, 1, 0}, std::vector<size_t>{3, 4, 5}}) {
                std::set<int> seen;
                for (const size_t column : order) {
                    const int name_index = bytes::u8(binary, offset + 1 + column);
                    if (name_index == 0 || !seen.insert(name_index).second) {
                        continue;
                    }
                    if (name_index > threshold_name_count) {
                        throw std::runtime_error(std::format("Skill {} points at threshold name {}, which does not exist", skill, name_index));
                    }
                    used.at(name_index)++;
                    out.thresholds.push_back({skill, threshold_columns.at(column), name_index, out.threshold_names.at(name_index)});
                }
            }
        }
        // The proof that the shape above is right: every one of the 217 names is used exactly once.
        for (int index = 1; index <= threshold_name_count; index++) {
            if (used.at(index) != 1) {
                throw std::runtime_error(std::format("Threshold name {} ({}) is used {} times instead of once", index, out.threshold_names.at(index), used.at(index)));
            }
        }
    }

    void read_decorations(const std::string& binary, game::data& out) {
        for (int item = first_decoration_item; item < static_cast<int>(out.item_names.size()); item++) {
            const size_t offset = decoration_table + static_cast<size_t>(item - first_decoration_item) * decoration_record;
            const int slot_size = bytes::u8(binary, offset + 4);
            const int first_skill = bytes::u8(binary, offset + 12);
            const int first_points = bytes::s8(binary, offset + 13);
            const int second_skill = bytes::u8(binary, offset + 14);
            // past the last decoration the bytes are something else, and this is where that shows
            if (slot_size < 1 || slot_size > 3 || first_skill < 1 || first_skill > skill_count || first_points == 0 || second_skill > skill_count) {
                break;
            }
            game::decoration decoration;
            decoration.item_index = item;
            decoration.name = out.item_names.at(item);
            decoration.slot_size = slot_size;
            decoration.colour = game::decoration_colour(binary, item);
            decoration.price = game::decoration_price(binary, item);
            decoration.skills.push_back({first_skill, first_points});
            const int second_points = bytes::s8(binary, offset + 15);
            if (second_skill != 0 && second_points != 0) {
                decoration.skills.push_back({second_skill, second_points});
            }
            out.decorations.push_back(std::move(decoration));
        }
    }

    void read_weapons(const std::string& binary, const game::loaded_module& eboot, const iso::text_archive& archive, game::data& out) {
        const game::two_attributes pairs = game::read_two_attributes(binary);
        for (const bool ranged : {false, true}) {
            const std::vector<std::string> names = archive.strings(ranged ? ranged_section : melee_section);
            const std::vector<std::string> descriptions =
                game::gear_descriptions(eboot, ranged ? ranged_descriptions : melee_descriptions, archive.strings((ranged ? ranged_section : melee_section) + 1), names.size());
            // index 0 is the empty weapon, in the game "Nothing equipped"
            for (size_t index = 1; index < names.size(); index++) {
                if (index >= first_index_of_other_class_table) {
                    throw std::runtime_error(std::format("Weapon {} takes its class from a table the import does not read", index));
                }
                const size_t offset = ranged ? ranged_stats + (index - 1) * ranged_record : melee_stats + index * melee_record;
                game::weapon weapon;
                weapon.ranged = ranged;
                weapon.index = static_cast<int>(index);
                weapon.name = names.at(index);
                weapon.description = descriptions.at(index);
                weapon.rarity = bytes::u8(binary, offset + (ranged ? 18 : 2)) + 1;
                weapon.price = bytes::u32(binary, offset + (ranged ? 20 : 4));
                weapon.attack = bytes::u16(binary, offset + (ranged ? 24 : 10));
                // the slots of a ranged weapon are the last byte of its record, which sits one record
                // further than everything else, the same shift the armor records have. what used to be
                // read at +19 is a bowgun only field: it is 0 for 87 of the 89 bows
                weapon.slots = bytes::u8(binary, offset + (ranged ? 28 : 18));
                weapon.weapon_class = bytes::u8(binary, weapon_class_table + bytes::u16(binary, offset + (ranged ? ranged_game_record : 0)));
                weapon.attack_factor = game::read_attack_factor(binary, weapon.weapon_class);
                weapon.box_order = ranged ? bytes::u16(binary, offset + ranged_game_record + 14) : bytes::u8(binary, offset + 21);
                if (ranged) {
                    game::read_ranged_properties(binary, offset, weapon);
                    if (weapon.weapon_class == bow_class) {
                        weapon.coatings = game::read_coatings(eboot, weapon.index);
                    } else {
                        weapon.ammo = game::read_loaded_ammo(eboot, weapon.index);
                        weapon.rapid = game::read_rapid_fire(eboot, weapon.index);
                    }
                } else {
                    game::read_blade_properties(binary, offset, pairs, weapon);
                    if (weapon.weapon_class == hunting_horn_class) {
                        weapon.notes.assign_range(game::read_horn_notes(eboot, bytes::u8(binary, offset + 19)));
                    } else if (weapon.weapon_class == gunlance_class) {
                        weapon.shell = game::check_shell_row(bytes::u8(binary, offset + 19));
                    }
                }
                out.weapons.push_back(std::move(weapon));
            }
        }
        game::check_two_attributes(pairs, out.weapons);
    }

    void read_piece_recipes(const std::string& binary, game::data& out) {
        std::vector<size_t> piece_counts(std::to_underlying(game::piece_type::leggings) + 1, 0);
        for (const game::piece& piece : out.pieces) {
            piece_counts.at(std::to_underlying(piece.type))++;
        }
        const std::vector<std::vector<std::uint16_t>> table = recipe_table(binary, piece_recipe_table, "armor");
        for (size_t number = 0; number < table.size(); number++) {
            const std::vector<std::uint16_t>& record = table.at(number);
            const std::optional<game::piece_type> kind = recipe_type(record.at(0) & 0xFF);
            if (!kind.has_value()) {
                throw std::runtime_error(std::format("the armor recipe {} has the unknown kind {}", number, record.at(0) & 0xFF));
            }
            // the pointer counts the empty piece too, so it is one more than our index
            const int index = static_cast<int>(record.at(1)) - 1;
            if (index < 0 || static_cast<size_t>(index) >= piece_counts.at(std::to_underlying(*kind))) {
                throw std::runtime_error(std::format("the armor recipe {} names no piece", number));
            }
            game::recipe materials = recipe_materials(record, out.item_names.size(), "armor", number);
            const game::recipe_rule rule = recipe_rule_of(record, materials, "armor", number);
            out.piece_recipes.push_back({*kind, index, std::move(materials), rule});
        }
    }

    void read_weapon_recipes(const std::string& binary, game::data& out) {
        size_t melee_count = 0;
        size_t ranged_count = 0;
        for (const game::weapon& weapon : out.weapons) {
            (weapon.ranged ? ranged_count : melee_count)++;
        }
        // the table holds both kinds in one run
        const std::vector<std::vector<std::uint16_t>> table = recipe_table(binary, weapon_recipe_table, "weapon");
        for (size_t number = 0; number < table.size(); number++) {
            const std::vector<std::uint16_t>& record = table.at(number);
            const int kind = record.at(0) & 0xFF;
            if (kind != 5 && kind != 6) {
                throw std::runtime_error(std::format("the weapon recipe {} has the unknown kind {}", number, kind));
            }
            const bool ranged = kind == 6;
            game::recipe materials = recipe_materials(record, out.item_names.size(), "weapon", number);
            const game::recipe_rule rule = recipe_rule_of(record, materials, "weapon", number);
            // the smithy lists ?????? and draws the weapon
            if (record.at(1) >= first_stone_recipe) {
                out.stone_recipes.push_back({ranged, std::move(materials), rule});
                continue;
            }
            if (record.at(1) > (ranged ? ranged_count : melee_count)) {
                throw std::runtime_error(std::format("the weapon recipe {} makes weapon {}, which the game does not hold", number, record.at(1)));
            }
            out.weapon_recipes.push_back({ranged, record.at(1), std::move(materials), rule});
        }
    }

    void read_weapon_upgrades(const std::string& binary, game::data& out) {
        size_t melee_count = 0;
        size_t ranged_count = 0;
        for (const game::weapon& weapon : out.weapons) {
            (weapon.ranged ? ranged_count : melee_count)++;
        }
        for (const bool ranged : {false, true}) {
            const size_t base = ranged ? ranged_upgrades : melee_upgrades;
            const size_t count = ranged ? ranged_count : melee_count;
            for (size_t index = 1; index <= count; index++) {
                const std::vector<std::uint16_t> record = words(binary, base + index * upgrade_record, 14);
                const std::optional<game::recipe> materials = material_pairs(record, 0, out.item_names.size());
                std::vector<int> children;
                // up to six weapons follow the four materials
                for (size_t position = 8; position < 14; position++) {
                    const std::uint16_t child = record.at(position);
                    if (child > 0 && child <= count) {
                        children.push_back(child);
                    }
                }
                if (materials || !children.empty()) {
                    out.weapon_upgrades.push_back({ranged, static_cast<int>(index), materials.value_or(game::recipe()), children});
                }
            }
        }
    }

    void read_decoration_recipes(const std::string& binary, game::data& out) {
        std::vector<int> seen(out.item_names.size(), 0);
        const std::vector<std::vector<std::uint16_t>> table = recipe_table(binary, decoration_recipe_table, "decoration");
        for (size_t number = 0; number < table.size(); number++) {
            const std::vector<std::uint16_t>& record = table.at(number);
            const std::uint16_t item = record.at(1);
            if ((record.at(0) & 0xFF) != 0 || item == 0 || item >= out.item_names.size()) {
                throw std::runtime_error(std::format("the decoration recipe {} makes no item", number));
            }
            game::recipe materials = recipe_materials(record, out.item_names.size(), "decoration", number);
            const game::recipe_rule rule = recipe_rule_of(record, materials, "decoration", number);
            out.decoration_recipes.push_back({item, seen.at(item), std::move(materials), rule});
            seen.at(item)++;
        }
    }

    // every decoration that can be made has to be one of the decorations found in the table
    void check_decoration_range(const game::data& out) {
        std::set<int> known;
        for (const game::decoration& decoration : out.decorations) {
            known.insert(decoration.item_index);
        }
        std::set<int> from_recipes;
        for (const game::decoration_recipe& recipe : out.decoration_recipes) {
            if (!known.contains(recipe.item_index)) {
                throw std::runtime_error("Item " + out.item(recipe.item_index) + " has a decoration recipe but no decoration record");
            }
            from_recipes.insert(recipe.item_index);
        }
        if (from_recipes.size() != known.size()) {
            throw std::runtime_error(std::format("Of {} decorations only {} can be made, which the game does not do", known.size(), from_recipes.size()));
        }
    }
}

namespace {
    // every quest record, the model merges the ones that repeat across subfiles
    void read_quests(const iso::iso_image& image, game::data& out) {
        for (size_t number = first_quest_subfile; number <= last_quest_subfile; number++) {
            try {
                for (game::quest& quest : game::quests_in(iso::data_bin::subfile(image, number))) {
                    out.quests.push_back(std::move(quest));
                }
            }
            catch (const std::runtime_error& error) {
                throw std::runtime_error(std::format("Subfile {} of DATA.BIN: {}", number, error.what()));
            }
        }
    }

    // the file of every quest, the list repeats some of them
    std::vector<game::quest_content> read_contents(const iso::iso_image& image, const game::loaded_module& eboot, const std::vector<game::quest>& quests) {
        std::set<int> ids;
        std::vector<game::quest_content> out;
        for (const game::quest& quest : quests) {
            if (ids.insert(quest.id).second) {
                out.push_back(game::read_quest(eboot, quest.id, iso::data_bin::subfile(image, game::quest_subfile_of(eboot, quest.id))));
            }
        }
        return out;
    }

    // the names of the maps are right before what the quests ask for
    game::quest_words read_quest_words(const game::loaded_module& eboot, const game::loaded_module& sub, const iso::text_archive& archive, game::data& out) {
        const std::vector<std::string> strings = archive.strings(skill_section);
        const auto anchor = std::ranges::find(strings, requirement_anchor);
        if (anchor - strings.begin() <= game::map_count || strings.end() - anchor < requirement_count) {
            throw std::runtime_error("The text archive holds no text " + requirement_anchor + ", so what the quests ask for cannot be found");
        }
        if (*(anchor - 1 - game::map_count) != first_map) {
            throw std::runtime_error("The text archive holds no name " + first_map + " where the maps should be");
        }
        out.maps = game::read_maps(eboot, sub, {anchor - 1 - game::map_count, anchor - 1});
        std::map<int, int> areas;
        for (const game::map_sheet& map : out.maps) {
            areas.emplace(map.number, static_cast<int>(map.areas.size()));
        }
        return {static_cast<int>(out.item_names.size()), {anchor - 1, anchor - 1 + requirement_count}, std::move(areas)};
    }

    // the lists hold only names, the rest is in the files. The names in both have to be the same.
    void read_quest_sheets(const iso::iso_image& image, const game::loaded_module& eboot, const game::quest_words& words, std::vector<game::quest>& quests) {
        std::map<int, game::quest> sheets;
        for (game::quest& quest : quests) {
            if (!sheets.contains(quest.id)) {
                const std::string open = game::open_quest(eboot, quest.id, iso::data_bin::subfile(image, game::quest_subfile_of(eboot, quest.id)));
                sheets.emplace(quest.id, game::read_quest_sheet(eboot, open, quest.id, words));
            }
            const game::quest& sheet = sheets.at(quest.id);
            if (sheet.name != quest.name) {
                throw std::runtime_error(std::format("The quest {} is called {} in the list and {} in its file", quest.id, quest.name, sheet.name));
            }
            quest = sheet;
        }
    }

    // what the monsters give in the ranks they are met in
    void read_materials(const game::loaded_module& eboot, const game::loaded_module& task, const game::loaded_module& sub, game::data& out) {
        game::lived_ranks lived;
        for (std::vector<game::quest>* const list : {&out.quests, &out.event_quests}) {
            for (game::quest& quest : *list) {
                game::settle_creatures(task, out.maps, out.creatures, quest);
                game::settle_spots(eboot, sub, out.maps, quest);
                for (const game::quest_creature& one : quest.creatures) {
                    lived[one.kind].insert(quest.rank);
                }
            }
        }
        out.carves = game::read_carves(sub, lived, out.item_names);
        out.creature_rewards = game::read_creature_rewards(sub, lived, out.creatures, out.item_names);
    }

    // a quest that is asked for has to be in the reference
    void check_unlock(const game::data& from_game, const game::unlock& after) {
        for (const int id : after.quests) {
            if (!std::ranges::contains(from_game.quests, id, &game::quest::id)) {
                throw std::runtime_error(std::format("A vendor waits for the quest {}, which is not in the game", id));
            }
        }
    }

    void read_vendors(const iso::iso_image& image, const game::loaded_module& eboot, const game::loaded_module& task, const game::loaded_module& sub, const iso::text_archive& archive, game::data& out) {
        const game::loaded_module lobby = game::loaded_module::overlay(iso::data_bin::subfile(image, lobby_subfile), lobby_name, lobby_load_address);
        const game::progress_reader progress(eboot, sub);
        const int items = static_cast<int>(out.item_names.size());
        const std::vector<std::string> names = archive.strings(skill_section);
        const iso::text_archive village = iso::text_archive::from_iso(image, village_text_subfile);
        const auto places = std::ranges::find(names, first_trenya_place);
        if (names.end() - places < game::trenya_places) {
            throw std::runtime_error("The game does not name the places Trenya goes to");
        }
        out.sellers = {game::read_shops(eboot, lobby, progress),
                       game::read_offers(eboot, lobby),
                       {places, places + game::trenya_places},
                       game::read_trenya(lobby, sub, items),
                       game::read_farm(sub, progress, items),
                       game::read_veggie_trades(task, items),
                       game::read_veggie_spots(eboot, sub, out.maps),
                       game::read_veggie_gifts(task, items),
                       game::read_gifts(lobby, progress, items),
                       game::read_kitchen(sub, names, village.strings(village_words_section), village.strings(village_guides_section))};
        for (const game::shop_item& one : out.sellers.shops) {
            check_unlock(out, one.after);
        }
        for (const game::farm_item& one : out.sellers.farm) {
            check_unlock(out, one.after);
        }
        for (const game::gift& one : out.sellers.gifts) {
            check_unlock(out, one.after);
        }
    }

    // what the smithy draws and what the Felyne sells
    void read_lobby(const iso::iso_image& image, game::data& out) {
        const std::string module = iso::data_bin::subfile(image, lobby_subfile);
        if (!game::is_overlay(module, lobby_name, lobby_load_address)) {
            throw std::runtime_error(std::format("Subfile {} of DATA.BIN is not the overlay {} loaded where the Felyne lists are expected", lobby_subfile, lobby_name));
        }
        out.weapon_draws = game::weapon_draws(module, weapon_draw_table);
        std::set<std::pair<game::piece_type, int>> pieces;
        for (const game::piece& piece : out.pieces) {
            pieces.insert({piece.type, piece.index});
        }
        std::set<std::pair<bool, int>> weapons;
        for (const game::weapon& weapon : out.weapons) {
            weapons.insert({weapon.ranged, weapon.index});
        }
        const auto stage_lists = [&](const size_t table) { return game::felyne_lists(module, table, lobby_load_address); };
        const std::vector<std::vector<game::shop_entry>> weapon_lists = stage_lists(felyne_weapon_lists);
        for (size_t stage = 0; stage < weapon_lists.size(); stage++) {
            for (const game::shop_entry& entry : weapon_lists.at(stage)) {
                const bool ranged = entry.game_type == 6;
                if ((entry.game_type != 5 && !ranged) || !weapons.contains({ranged, entry.game_index})) {
                    throw std::runtime_error(std::format("The Felyne sells weapon {} of type {}, which the game does not hold", entry.game_index, entry.game_type));
                }
                out.felyne_weapons.push_back({ranged, entry.game_index, static_cast<int>(stage)});
            }
        }
        for (const auto& [table, female] : {std::pair{felyne_male_armor_lists, false}, std::pair{felyne_female_armor_lists, true}}) {
            const std::vector<std::vector<game::shop_entry>> armor_lists = stage_lists(table);
            for (size_t stage = 0; stage < armor_lists.size(); stage++) {
                for (const game::shop_entry& entry : armor_lists.at(stage)) {
                    const std::optional<game::piece_type> type = recipe_type(entry.game_type);
                    if (!type.has_value() || !pieces.contains({*type, entry.game_index - 1})) {
                        throw std::runtime_error(std::format("The Felyne sells armor piece {} of type {}, which the game does not hold", entry.game_index, entry.game_type));
                    }
                    out.felyne_pieces.push_back({*type, entry.game_index - 1, static_cast<int>(stage), female});
                }
            }
        }
    }
}

const std::string& game::data::item(const int index) const {
    return item_names.at(index);
}

const std::string& game::data::skill(const int number) const {
    return skill_names.at(number);
}

game::recipe_rule game::mark_keys(recipe& materials, const int rule, const std::array<int, 4>& marks) {
    if (rule < 0 || rule > 2) {
        throw std::runtime_error(std::format("has the unknown rule {}", rule));
    }
    bool any = false;
    for (size_t slot = 0; slot < marks.size(); slot++) {
        const int mark = marks.at(slot);
        if (mark != 0 && (mark != 1 || slot >= materials.size())) {
            throw std::runtime_error(std::format("has the key material mark {} at material {}", mark, slot + 1));
        }
        if (mark == 1) {
            materials.at(slot).key = true;
            any = true;
        }
    }
    const recipe_rule out = std::array{recipe_rule::keys, recipe_rule::always, recipe_rule::last_quest}.at(static_cast<size_t>(rule));
    if (any != (out == recipe_rule::keys)) {
        throw std::runtime_error(any ? "has key materials its rule does not read" : "has no key material");
    }
    return out;
}

bool game::is_ticket(const std::string& item_name) {
    // the game shortens some names to Tcket, and a Cricket also holds "cket" but is a material
    return item_name.ends_with("Ticket") || item_name.ends_with("Tcket") || item_name.ends_with("Ticket+");
}

game::data game::read_tables(const iso::iso_image& image) {
    if (!image.has(eboot_path)) {
        throw iso::iso_error(iso::iso_error::reason::not_fucomplete, "The ISO image holds no " + eboot_path + ", it is not a FUComplete ISO");
    }
    const std::string binary = image.file(eboot_path);
    if (binary.compare(0, 4, "\x7f" "ELF") != 0) {
        throw iso::iso_error(iso::iso_error::reason::not_fucomplete, "EBOOT.BIN is not a plain ELF, it is probably encrypted, so no table can be read");
    }
    if (!image.has(preload_path)) {
        throw iso::iso_error(iso::iso_error::reason::not_fucomplete, "The ISO image holds no " + preload_path + ", it is not a FUComplete ISO");
    }
    const iso::text_archive archive = iso::text_archive::from_iso(image);

    data out;
    const loaded_module eboot = loaded_module::eboot(binary);
    out.item_names = archive.strings(item_section);
    std::ranges::transform(archive.strings(item_description_section), std::back_inserter(out.item_descriptions), plain_description);
    out.combinations = read_combinations(eboot, static_cast<int>(out.item_names.size()));
    read_skills_and_thresholds(binary, archive, out);
    read_pieces(binary, eboot, archive, out);
    read_decorations(binary, out);
    read_weapons(binary, eboot, archive, out);
    read_piece_recipes(binary, out);
    read_weapon_recipes(binary, out);
    read_weapon_upgrades(binary, out);
    read_decoration_recipes(binary, out);
    check_decoration_range(out);
    read_lobby(image, out);
    read_quests(image, out);
    const loaded_module task = loaded_module::overlay(iso::data_bin::subfile(image, task_subfile), task_name, task_load_address);
    const std::vector<std::string> texts = archive.strings(monster_name_section);
    const std::vector<std::string> names = monster_names(texts);
    out.monsters = read_monsters(eboot, task, names);
    const std::vector<quest_content> quests = read_contents(image, eboot, out.quests);
    const subfile_reader subfile = [&image](const size_t number) { return iso::data_bin::subfile(image, number); };
    const loaded_module sub = loaded_module::overlay(iso::data_bin::subfile(image, sub_subfile), sub_name, sub_load_address);
    const quest_words words = read_quest_words(eboot, sub, archive, out);
    read_quest_sheets(image, eboot, words, out.quests);
    out.event_quests = read_event_quests(eboot, subfile, words);
    const std::map<int, int> clear_bits = read_clear_bits(eboot);
    for (quest& one : out.quests) {
        one.clear_bit = clear_bits.at(one.id);
    }
    for (monster& one : out.monsters) {
        one.ranks = ranks_of(task, quests, one.kind);
    }
    out.creatures = read_creatures(eboot, task, subfile, texts, names, out.monsters);
    read_materials(eboot, task, sub, out);
    read_vendors(image, eboot, task, sub, archive, out);
    for (const map_sheet& map : out.maps) {
        if (!out.map_pictures.contains(map.picture)) {
            out.map_pictures.emplace(map.picture, map_picture_of(map, tmh_images(iso::data_bin::subfile(image, map.picture)).at(0)));
        }
    }
    read_signs(loaded_module::overlay(iso::data_bin::subfile(image, lobby_subfile), lobby_name, lobby_load_address), out.maps);
    out.note_colours = read_note_colours(eboot);
    out.songs = read_songs(eboot, task, iso::text_archive::from_iso(image, quest_text_subfile).strings(quest_text_section));
    hunter_moves hunter = read_hunter_moves({eboot, task, sub}, subfile);
    out.animations = std::move(hunter.animations);
    out.moves = std::move(hunter.moves);
    out.code_values = read_code_values({eboot, task, sub}, code_value_sources());
    std::ranges::move(read_busy_frames({eboot, task, sub}, out.animations, busy_sources()), std::back_inserter(out.code_values));
    out.class_factors = read_class_factors(task);
    out.shells = read_shells(task);
    out.wyvern_fires = read_wyvern_fires(task);
    out.ammo_kinds = read_ammo(eboot, task, out.item_names);
    out.arrows = read_arrows(task);
    out.arrow_poison = read_arrow_poison(task);
    const std::vector<rgba_image> sheet = tmh_images(iso::data_bin::subfile(image, icon_subfile));
    out.icons = read_icons(binary, sheet);
    const std::vector<rgba_image> marks = tmh_images(iso::data_bin::subfile(image, status_subfile));
    std::ranges::move(read_status_icons(binary, marks), std::back_inserter(out.icons));
    out.icons.push_back(read_note_icon(binary, marks));
    out.card_pictures = read_card_pictures(binary, marks, tmh_images(iso::data_bin::subfile(image, sign_subfile)), out.maps);
    std::set<int> item_icons;
    for (size_t item = 0; item < out.item_names.size(); item++) {
        out.item_looks.push_back(item_look_of(binary, static_cast<int>(item)));
        out.item_records.push_back(read_item_record(eboot, static_cast<int>(item)));
        if (item > 0) {
            item_icons.insert(out.item_looks.back().icon);
        }
    }
    std::ranges::move(read_item_icons(binary, sheet, item_icons), std::back_inserter(out.icons));
    std::set<int> monster_icons;
    for (const creature& one : out.creatures) {
        monster_icons.insert(one.icon);
    }
    std::ranges::move(read_monster_icons(sheet, monster_icons), std::back_inserter(out.icons));
    out.save = read_save_cipher(binary, image.file(preload_path));
    std::vector<quest*> asking;
    for (std::vector<quest>* const list : {&out.quests, &out.event_quests}) {
        std::ranges::transform(*list, std::back_inserter(asking), [](quest& one) { return &one; });
    }
    out.routes = plan_routes(out.maps, out.creatures, asking);
    read_nests({eboot, task, sub}, out.maps, subfile, out.routes);
    for (creature_route& one : out.routes) {
        settle_spots(eboot, sub, out.maps, one);
    }
    return out;
}

game::data game::read(const iso::iso_image& image, const motion_watch& watch) {
    data out = read_tables(image);
    simulated_monsters simulated = fight_sources(image, out).simulate_all(watch);
    out.monsters = std::move(simulated.monsters);
    out.routes = std::move(simulated.routes);
    return out;
}

game::fight_sources::fight_sources(const iso::iso_image& image, const data& tables)
    : eboot(loaded_module::eboot(image.file(eboot_path))), task(loaded_module::overlay(iso::data_bin::subfile(image, task_subfile), task_name, task_load_address)),
      sub(loaded_module::overlay(iso::data_bin::subfile(image, sub_subfile), sub_name, sub_load_address)), monsters(tables.monsters), maps(tables.maps), routes(tables.routes), ways(tables.monsters.size()) {
    const std::vector<quest_content> quests = read_contents(image, eboot, tables.quests);
    const subfile_reader subfile = [&image](const size_t number) { return iso::data_bin::subfile(image, number); };
    for (const monster& one : monsters) {
        sources.push_back({read_monster_files(subfile, one.kind), places_of(quests, one.kind)});
        if (can_be_followed(one.kind)) {
            lay_grounds(sources.back(), subfile);
        }
    }
    for (std::size_t number = 0; number < routes.size(); number++) {
        const int kind = routes[number].kind;
        const int fighter = std::ranges::find(tables.creatures, kind, &creature::kind)->fighter;
        ways.at(static_cast<std::size_t>(std::ranges::find(monsters, fighter, &monster::kind) - monsters.begin())).push_back(number);
        if (fighter != kind && !others.contains(kind)) {
            others.emplace(kind, read_monster_files(subfile, kind));
        }
    }
}

std::vector<game::creature_route> game::fight_sources::follow(const std::vector<std::size_t>& numbers, const motion_watch& watch) const {
    std::vector<creature_route> out = routes;
    const auto files_of = [this](const int kind) -> const monster_files& {
        const auto fighter = std::ranges::find(monsters, kind, &monster::kind);
        return fighter != monsters.end() ? sources.at(static_cast<std::size_t>(fighter - monsters.begin())).files : others.at(kind);
    };
    follow_routes({eboot, task, sub}, maps, files_of, numbers, out, watch);
    for (creature_route& one : out) {
        settle_spots(eboot, sub, maps, one);
    }
    return out;
}

game::simulated_monsters game::fight_sources::simulate(std::vector<monster> fighting, const std::vector<monster_source>& with, const std::vector<std::size_t>& numbers, const motion_watch& watch) const {
    const int walks = static_cast<int>(numbers.size());
    int fights = 0;
    motion_watch of_fights = watch;
    motion_watch of_walks = watch;
    if (watch.progress) {
        of_fights.progress = [&](const int done, const int all) {
            fights = all;
            watch.progress(done, all + walks);
        };
        of_walks.progress = [&](const int done, const int all) { watch.progress(fights + done, fights + all); };
    }
    read_motion({eboot, task, sub}, with, fighting, of_fights);
    return {std::move(fighting), follow(numbers, of_walks)};
}

game::simulated_monsters game::fight_sources::simulate_all(const motion_watch& watch) const {
    return simulate(monsters, sources, std::views::iota(std::size_t{0}, routes.size()) | std::ranges::to<std::vector>(), watch);
}

game::simulated_monsters game::fight_sources::simulate_one(const std::size_t number, const motion_watch& watch) const {
    return simulate({monsters.at(number)}, {sources.at(number)}, ways.at(number), watch);
}

std::vector<game::creature_route> game::fight_sources::follow_all(const motion_watch& watch) const {
    return follow(std::views::iota(std::size_t{0}, routes.size()) | std::ranges::to<std::vector>(), watch);
}
