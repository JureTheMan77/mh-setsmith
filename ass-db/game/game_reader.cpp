#include "game_data.h"

#include <algorithm>
#include <bit>
#include <format>
#include <iterator>
#include <map>
#include <optional>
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
        size_t section; // field of the text archive that holds the names
    };

    const std::vector<armor_table> armor_tables = {
        {game::piece_type::helmet, 1436984, 8},
        {game::piece_type::plate, 1454424, 10},
        {game::piece_type::gauntlets, 1471224, 12},
        {game::piece_type::waist, 1487664, 14},
        {game::piece_type::leggings, 1504024, 16},
    };
    constexpr size_t armor_record = 40;

    // seven upgrade classes: the sphere (u16 item, s16 amount) and the price factor and base (two float32)
    constexpr size_t upgrade_sphere_table = 1399224;
    constexpr size_t upgrade_sphere_record = 28;
    constexpr size_t upgrade_factor_table = 1528272;

    constexpr size_t skill_section = 1;
    const std::string skill_anchor = "Torso Inc"; // skill number 1, which is how the array is found
    constexpr int skill_count = 99;
    constexpr int threshold_name_count = 217; // name index 0 is "No Skill" and belongs to no threshold
    constexpr size_t item_section = 2;

    // false is blade weapons and bows, true is bowguns
    constexpr size_t melee_section = 4;
    constexpr size_t ranged_section = 6;
    constexpr size_t melee_stats = 1399420;
    constexpr size_t melee_record = 24;
    constexpr size_t ranged_stats = 1427032;
    constexpr size_t ranged_record = 28;
    // the game record of a ranged weapon starts 16 bytes after the one read here, its u16 at +0 indexes the class table
    constexpr size_t ranged_game_record = 16;
    constexpr size_t weapon_class_table = 1523512;
    // from this index on the game takes the class from another table, the weapons of the game end below it
    constexpr size_t first_index_of_other_class_table = 0x5DD;
    // a pointer of the EBOOT minus this is its place in the file
    constexpr std::uint32_t eboot_base = 0x08801A4C;
    constexpr size_t attack_factor_table = 0x1366B8; // u32 by class
    constexpr size_t sharpness_table = 0x174CEC; // a pointer by class to rows of seven s16
    constexpr size_t sharpness_row = 14;
    constexpr size_t two_attribute_table = 0x175208; // the dual blades with two attributes, up to weapon -1
    constexpr size_t two_attribute_record = 10;
    constexpr size_t most_two_attribute_records = 100;
    constexpr size_t bowgun_stage_table = 0x174EF8; // four pointers to a row by stage
    constexpr size_t bowgun_stage_row = 0x18;
    constexpr size_t shot_table = 0x1748E8; // rows of four u8

    constexpr size_t decoration_table = 1520800;
    constexpr int first_decoration_item = 948;
    constexpr size_t decoration_record = 16;

    constexpr size_t threshold_table = 1774253;
    constexpr size_t threshold_record = 7;
    // one column per possible value, and the value is the column, not a stored number
    const std::vector<int> threshold_columns = {-20, -15, -10, 10, 15, 20};

    // Recipe tables at the addresses the game reads them from (0x08938D14, 0x08946828, 0x0894BB24).
    // A record: u8 kind, u8 flag, u16 piece or item, four pairs of u16 item and u16 amount,
    // four key material marks and a u16 serial. A table ends at kind 0xFF.
    constexpr size_t recipe_record = 26;
    constexpr size_t piece_recipe_table = 1274568;
    constexpr size_t weapon_recipe_table = 1330652;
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

    // The records of one recipe table as 13 words each, word 0 holding kind and flag, word 1 the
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

    void read_pieces(const std::string& binary, const iso::text_archive& archive, game::data& out) {
        const std::array<game::upgrade_class, 7> classes = read_upgrade_classes(binary, out);
        for (const armor_table& table : armor_tables) {
            std::vector<std::string> names = archive.strings(table.section);
            if (names.empty()) {
                throw std::runtime_error("The text archive section of an armor piece type is empty");
            }
            // the first name is the empty item, which the empty record before the table belongs to
            names.erase(names.begin());
            for (size_t index = 0; index < names.size(); index++) {
                const size_t offset = table.base + index * armor_record;
                game::piece piece;
                piece.type = table.type;
                piece.index = static_cast<int>(index);
                piece.name = names.at(index);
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

    size_t pointer_at(const std::string& binary, const size_t offset) {
        const std::uint32_t address = bytes::u32(binary, offset);
        if (address < eboot_base) {
            throw std::runtime_error(std::format("The pointer {:#x} at {:#x} points outside the game program", address, offset));
        }
        return address - eboot_base;
    }

    // the element or status of a weapon record: a kind from 1 on and its value, both 0 without one
    void add_attribute(game::weapon& weapon, const std::vector<game::attribute_kind>& kinds, const int kind, const int value) {
        if (kind == 0 && value == 0) {
            return;
        }
        if (kind < 1 || static_cast<size_t>(kind) > kinds.size() || value < 1) {
            throw std::runtime_error(std::format("Weapon {} has the attribute {} with the value {}, which the game does not have", weapon.name, kind, value));
        }
        weapon.attributes.push_back({kinds.at(kind - 1), value});
    }

    const std::vector<game::attribute_kind> elements = {game::attribute_kind::fire, game::attribute_kind::water, game::attribute_kind::thunder, game::attribute_kind::dragon,
                                                        game::attribute_kind::ice};
    const std::vector<game::attribute_kind> statuses = {game::attribute_kind::poison, game::attribute_kind::paralysis, game::attribute_kind::sleep};

    // the dual blades with two attributes, by weapon index; their own records hold none
    std::map<int, std::vector<game::weapon_attribute>> read_two_attributes(const std::string& binary) {
        using enum game::attribute_kind;
        const std::map<int, game::attribute_kind> bits = {{0x1, sleep}, {0x2, poison}, {0x4, paralysis}, {0x10, fire}, {0x20, water}, {0x40, thunder}, {0x80, ice}, {0x100, dragon}};
        std::map<int, std::vector<game::weapon_attribute>> out;
        for (size_t number = 0; number < most_two_attribute_records; number++) {
            const size_t offset = two_attribute_table + number * two_attribute_record;
            const std::uint16_t weapon = bytes::u16(binary, offset);
            if (weapon == 0xFFFF) {
                return out;
            }
            std::vector<game::weapon_attribute> both;
            for (const size_t at : {offset + 2, offset + 6}) {
                const auto kind = bits.find(bytes::u16(binary, at));
                const int value = static_cast<std::int16_t>(bytes::u16(binary, at + 2));
                if (kind == bits.end() || value < 1) {
                    throw std::runtime_error(std::format("Weapon {} of the table of two attributes has one the game does not have", weapon));
                }
                both.push_back({kind->second, value});
            }
            out.emplace(weapon, std::move(both));
        }
        throw std::runtime_error("The table of weapons with two attributes has no end");
    }

    void read_blade_properties(const std::string& binary, const size_t offset, const std::map<int, std::vector<game::weapon_attribute>>& two_attributes, game::weapon& weapon) {
        weapon.defence = bytes::u8(binary, offset + 12);
        weapon.affinity = bytes::s8(binary, offset + 13);
        add_attribute(weapon, elements, bytes::u8(binary, offset + 14), bytes::u8(binary, offset + 15));
        add_attribute(weapon, statuses, bytes::u8(binary, offset + 16), bytes::u8(binary, offset + 17));
        if (const auto both = two_attributes.find(weapon.index); both != two_attributes.end()) {
            weapon.attributes.insert(weapon.attributes.end(), both->second.begin(), both->second.end());
        }
        if (weapon.attributes.size() > 2) {
            throw std::runtime_error(std::format("Weapon {} has {} attributes", weapon.name, weapon.attributes.size()));
        }
        game::weapon_sharpness sharpness{};
        sharpness.level = bytes::u8(binary, offset + 9);
        const size_t row = pointer_at(binary, sharpness_table + 4 * static_cast<size_t>(weapon.weapon_class)) + bytes::u8(binary, offset + 8) * sharpness_row;
        for (size_t colour = 0; colour < sharpness.bounds.size(); colour++) {
            sharpness.bounds.at(colour) = static_cast<std::int16_t>(bytes::u16(binary, row + 2 * colour));
        }
        if (sharpness.level > 6 || sharpness.bounds.front() < 0 || !std::ranges::is_sorted(sharpness.bounds)) {
            throw std::runtime_error(std::format("Weapon {} has a sharpness the game does not have", weapon.name));
        }
        weapon.sharpness = sharpness;
    }

    void read_ranged_properties(const std::string& binary, const size_t offset, game::weapon& weapon) {
        constexpr int bow = 10;
        weapon.defence = bytes::u8(binary, offset + 26);
        weapon.affinity = bytes::s8(binary, offset + 29);
        const int recoil_or_levels = bytes::u8(binary, offset + 27);
        if (weapon.weapon_class == bow) {
            add_attribute(weapon, elements, bytes::u8(binary, offset + 33), bytes::u8(binary, offset + 34));
            weapon.charge_levels = recoil_or_levels;
            if (weapon.charge_levels < 2 || weapon.charge_levels > 4) {
                throw std::runtime_error(std::format("Bow {} has {} charge levels", weapon.name, weapon.charge_levels));
            }
            // Capacity Up adds one level, four are the most
            const int reachable = std::min(weapon.charge_levels + 1, 4);
            for (int level = 0; level < reachable; level++) {
                const int kind = bytes::u8(binary, shot_table + 4 * static_cast<size_t>(bytes::u8(binary, offset + 32)) + level);
                if (kind > 14) {
                    throw std::runtime_error(std::format("Bow {} has the shot {}, which the game does not have", weapon.name, kind));
                }
                weapon.shots.push_back(kind);
            }
            return;
        }
        game::bowgun_stats bowgun{};
        bowgun.reload = bytes::s8(binary, offset + 35) + 3;
        bowgun.recoil = recoil_or_levels;
        const int stages = bytes::u8(binary, offset + 19);
        if (bowgun.reload < 0 || bowgun.reload > 9 || bowgun.recoil > 6 || stages > 3) {
            throw std::runtime_error(std::format("Bowgun {} has a reload, recoil or stage table the game does not have", weapon.name));
        }
        const size_t row = pointer_at(binary, bowgun_stage_table + 4 * static_cast<size_t>(stages));
        for (size_t stage = 0; stage < bowgun.stage_attack.size(); stage++) {
            bowgun.stage_attack.at(stage) = static_cast<std::int16_t>(bytes::u16(binary, row + stage * bowgun_stage_row));
        }
        weapon.bowgun = bowgun;
    }

    void read_weapons(const std::string& binary, const iso::text_archive& archive, game::data& out) {
        const std::map<int, std::vector<game::weapon_attribute>> two_attributes = read_two_attributes(binary);
        for (const bool ranged : {false, true}) {
            const std::vector<std::string> names = archive.strings(ranged ? ranged_section : melee_section);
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
                weapon.rarity = bytes::u8(binary, offset + (ranged ? 18 : 2)) + 1;
                weapon.price = bytes::u32(binary, offset + (ranged ? 20 : 4));
                weapon.attack = bytes::u16(binary, offset + (ranged ? 24 : 10));
                // the slots of a ranged weapon are the last byte of its record, which sits one record
                // further than everything else, the same shift the armor records have. what used to be
                // read at +19 is a bowgun only field: it is 0 for 87 of the 89 bows
                weapon.slots = bytes::u8(binary, offset + (ranged ? 28 : 18));
                weapon.weapon_class = bytes::u8(binary, weapon_class_table + bytes::u16(binary, offset + (ranged ? ranged_game_record : 0)));
                weapon.attack_factor = static_cast<int>(bytes::u32(binary, attack_factor_table + 4 * static_cast<size_t>(weapon.weapon_class)));
                if (ranged) {
                    read_ranged_properties(binary, offset, weapon);
                } else {
                    read_blade_properties(binary, offset, two_attributes, weapon);
                }
                out.weapons.push_back(std::move(weapon));
            }
        }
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
            out.piece_recipes.push_back({*kind, index, recipe_materials(record, out.item_names.size(), "armor", number)});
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
            // from 1501 on the entries are rusted weapons, which have to be dug up and have no name
            if (record.at(1) > (ranged ? ranged_count : melee_count)) {
                out.buried_weapon_recipes++;
                continue;
            }
            out.weapon_recipes.push_back({ranged, record.at(1), std::move(materials)});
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
                for (size_t position = 8; position <= 10; position++) {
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
            out.decoration_recipes.push_back({item, seen.at(item), recipe_materials(record, out.item_names.size(), "decoration", number)});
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

    void read_felyne_offer(const iso::iso_image& image, game::data& out) {
        const std::string module = iso::data_bin::subfile(image, lobby_subfile);
        if (!game::is_overlay(module, lobby_name, lobby_load_address)) {
            throw std::runtime_error(std::format("Subfile {} of DATA.BIN is not the overlay {} loaded where the Felyne lists are expected", lobby_subfile, lobby_name));
        }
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

bool game::is_ticket(const std::string& item_name) {
    // the game shortens some names to Tcket, and a Cricket also holds "cket" but is a material
    return item_name.ends_with("Ticket") || item_name.ends_with("Tcket") || item_name.ends_with("Ticket+");
}

game::data game::read(const iso::iso_image& image) {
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
    out.item_names = archive.strings(item_section);
    read_skills_and_thresholds(binary, archive, out);
    read_pieces(binary, archive, out);
    read_decorations(binary, out);
    read_weapons(binary, archive, out);
    read_piece_recipes(binary, out);
    read_weapon_recipes(binary, out);
    read_weapon_upgrades(binary, out);
    read_decoration_recipes(binary, out);
    check_decoration_range(out);
    read_felyne_offer(image, out);
    read_quests(image, out);
    const std::vector<rgba_image> sheet = tmh_images(iso::data_bin::subfile(image, icon_subfile));
    out.icons = read_icons(binary, sheet);
    std::ranges::move(read_status_icons(binary, tmh_images(iso::data_bin::subfile(image, status_subfile))), std::back_inserter(out.icons));
    std::set<int> item_icons;
    for (size_t item = 0; item < out.item_names.size(); item++) {
        out.item_looks.push_back(item_look_of(binary, static_cast<int>(item)));
        if (item > 0) {
            item_icons.insert(out.item_looks.back().icon);
        }
    }
    std::ranges::move(read_item_icons(binary, sheet, item_icons), std::back_inserter(out.icons));
    out.save = read_save_cipher(binary, image.file(preload_path));
    return out;
}
