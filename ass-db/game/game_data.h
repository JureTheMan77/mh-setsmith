//
// Everything this program reads out of the game itself.
//
// The offsets and record shapes below were found by comparing against known values and are
// documented here. Two of them are easy to get wrong:
//
//   * the record of armor piece N really starts at base + N * 40 - 8, which is where the flags
//     byte (bit 0 male, bit 1 female, bit 2 blademaster, bit 3 gunner) and the rarity at -7 live,
//     while defence and the rest are read from base + N * 40. Reading the flags at +32 takes them
//     from the next piece and was wrong for 263 of 2091 records until 2026-08-04.
//   * skill threshold values are not stored at all, the column of the record carries them
//

#ifndef MHFU_ASS_DB_GAME_DATA_H
#define MHFU_ASS_DB_GAME_DATA_H

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "../iso/iso_image.h"
#include "icon_sheet.h"
#include "quest_card.h"
#include "save_keys.h"

#include "animation_reader.h"
#include "attribute_kind.h"
#include "code_value.h"
#include "combination.h"
#include "item_record.h"
#include "map_sheet.h"
#include "creature.h"
#include "creature_route.h"
#include "monster.h"
#include "motion_watch.h"
#include "move.h"
#include "quest.h"
#include "shot.h"
#include "song.h"
#include "vendors.h"

namespace game {
    // the five armor piece types, with the same ids as mhfu.ARMOR_PIECE_TYPES
    enum class piece_type { helmet = 1, plate = 2, gauntlets = 3, waist = 4, leggings = 5 };

    struct skill_points {
        int skill_number;
        int points;
    };

    // what one upgrade step of a class costs: price times factor plus base, and one sphere item
    struct upgrade_class {
        float factor;
        float base;
        int item_index;
        int amount;
    };

    struct upgrade_step {
        int level; // the level the step reaches, from 1
        std::uint32_t price;
        int item_index;
        int amount;
        bool extended; // only after quest 3233, Absolute Zero
    };

    struct piece {
        piece_type type;
        int index; // position in the name list of the game
        std::string name;
        int defence;
        int slots;
        int rarity;
        int fire;
        int water;
        int thunder;
        int dragon;
        int ice;
        bool male;
        bool female;
        bool blademaster;
        bool gunner;
        std::vector<skill_points> skills;
        std::uint32_t price = 0; // as stored, the smithy charges half of it
        std::vector<upgrade_step> upgrades{};
        std::string description{};
        int box_order = 0; // where the item box of the game sorts it within its type
    };

    struct threshold {
        int skill_number;
        int value; // -20, -15, -10, 10, 15 or 20
        int name_index;
        std::string name;
    };

    struct decoration {
        int item_index; // decorations are items, and the record is indexed by the item
        std::string name;
        int slot_size;
        int colour; // 0xRRGGBB of the decoration's icon
        std::vector<skill_points> skills;
        std::uint32_t price; // of the item record, the smithy charges half of it
    };

    // an element or a status, the game shows ten times the value
    struct weapon_attribute {
        attribute_kind kind;
        int value;
    };

    struct weapon_sharpness {
        int level; // 0 to 6, the bar shows 150 + 50 * level
        std::array<int, 7> bounds; // where red, orange, yellow, green, blue, white and purple end
    };

    struct bowgun_stats {
        int reload; // 0 slowest to 9 fastest
        int recoil; // 0 strongest to 6 weakest
        std::array<int, 5> stage_attack; // raw attack each stage adds
        double shot_speed; // at the last stage, of every ammo times this
        double shot_reach; // the ranges times this
        double shot_spread; // of every ammo times this
        double shot_fall; // what chance does to the fall times this
        double shot_sway; // to the side, times this
    };

    struct weapon {
        bool ranged; // false for blade weapons, true for bows and bowguns
        int index;
        std::string name;
        int rarity;
        std::uint32_t price;
        int attack; // raw attack, the game multiplies it by a factor of the weapon class
        int slots;
        int weapon_class; // 0 to 10 as in the game
        int attack_factor = 0; // of the class, the game shows attack * factor / 100
        int defence = 0;
        int affinity = 0; // in percent, can be negative
        std::vector<weapon_attribute> attributes{}; // two only for some dual blades
        std::optional<weapon_sharpness> sharpness{}; // blade weapons
        std::optional<bowgun_stats> bowgun{};
        std::vector<int> shots{}; // of a bow by charge level, 0 to 4 Rapid 1 to 5, then Scatter and Pierce
        int charge_levels = 0; // of a bow, a shot past them needs Capacity Up
        std::vector<int> notes{}; // of a hunting horn, three
        std::optional<int> shell{}; // the row of a Gunlance
        std::vector<loaded_ammo> ammo{}; // of a bowgun
        std::vector<rapid_fire> rapid{};
        std::vector<coating> coatings{}; // of a bow
        std::string description{};
        int box_order = 0; // where the item box of the game sorts it within its class
    };

    // when the smithy shows a recipe
    enum class recipe_rule {
        keys, // once every key material was obtained
        always,
        last_quest // once quest 3233 is done
    };

    struct material {
        int item_index;
        int amount;
        bool key = false;
    };

    using recipe = std::vector<material>;

    struct piece_recipe {
        piece_type type;
        int index;
        recipe materials;
        recipe_rule rule = recipe_rule::keys;
    };

    struct weapon_recipe {
        bool ranged;
        int index;
        recipe materials;
        recipe_rule rule = recipe_rule::keys;
    };

    // a recipe the smithy lists as ??????, its stone gives one of the weapons of a weapon_draw
    struct stone_recipe {
        bool ranged;
        recipe materials;
        recipe_rule rule;
    };

    // in percent, for the weapons of a draw in their order
    constexpr std::array<int, 3> draw_chances = {5, 25, 70};

    struct weapon_draw {
        int item_index;
        bool ranged;
        std::array<int, 3> weapons; // weapon indexes, the rarest first
    };

    // the table of draws at an offset of the module, runtime_error on a broken record
    std::vector<weapon_draw> weapon_draws(const std::string& module, size_t table);

    struct weapon_upgrade {
        bool ranged;
        int index; // the weapon this upgrade leads to
        recipe materials;
        std::vector<int> children; // weapons this one upgrades into
    };

    struct decoration_recipe {
        int item_index;
        int variant; // zero for the first recipe, one for the second one the game also accepts
        recipe materials;
        recipe_rule rule = recipe_rule::keys;
    };

    // one entry of a shop list: game type 0 leggings, 1 to 4 helmet to waist, 5 blade weapon, 6 ranged weapon
    struct shop_entry {
        int game_type;
        int game_index; // armor: piece index + 1, weapons: weapon index
    };

    // whether module starts with the header of the overlay name: MWo3, load_address at +8, name with its zero at +32
    [[nodiscard]] bool is_overlay(const std::string& module, const std::string& name, std::uint32_t load_address);

    // the four stage lists behind a table of four u32 pointers at pointer_table, each list ends at u16 0xFFFF
    std::vector<std::vector<shop_entry>> felyne_lists(const std::string& module, size_t pointer_table, std::uint32_t load_address);

    // a piece the Felyne beside the smithy sells, from the list for one sex
    struct felyne_piece {
        piece_type type;
        int index; // as piece::index
        int stage;
        bool female;
    };

    struct felyne_weapon {
        bool ranged;
        int index;
        int stage;
    };

    // the numbers and names of the quests of one subfile of DATA.BIN, runtime_error on a broken record
    std::vector<quest> quests_in(const std::string& subfile);

    struct data {
        std::vector<std::string> item_names; // index 0 is the empty slot of a recipe, not an item
        std::vector<std::string> item_descriptions; // index as item_names
        std::vector<combination> combinations;
        std::vector<std::string> skill_names; // index 0 unused, 1 to 99 by skill number
        std::vector<std::string> threshold_names; // index 0 is "No Skill"
        std::vector<piece> pieces;
        std::vector<threshold> thresholds;
        std::vector<decoration> decorations;
        std::vector<weapon> weapons;
        std::vector<piece_recipe> piece_recipes;
        std::vector<weapon_recipe> weapon_recipes;
        std::vector<stone_recipe> stone_recipes;
        std::vector<weapon_draw> weapon_draws;
        std::vector<weapon_upgrade> weapon_upgrades;
        std::vector<decoration_recipe> decoration_recipes;
        std::vector<felyne_piece> felyne_pieces;
        std::vector<felyne_weapon> felyne_weapons;
        std::vector<quest> quests;
        std::vector<quest> event_quests; // apart, the fights know nothing of them
        std::vector<map_sheet> maps;
        std::map<std::size_t, rgba_image> map_pictures; // by map_sheet::picture
        std::vector<card_picture> card_pictures; // of the quests
        std::vector<monster> monsters;
        std::vector<creature> creatures; // all of them, for the reference
        std::vector<creature_route> routes; // of the large ones, only read_routes fills it
        std::vector<carve> carves;
        std::vector<creature_reward> creature_rewards;
        vendors sellers;
        std::vector<int> note_colours; // of the notes 1 to 7, 0xRRGGBB
        std::vector<song> songs;
        std::map<int, animation_lengths> animations; // by weapon class, -1 for the ones every class has
        std::vector<move> moves;
        std::vector<code_value> code_values;
        std::vector<class_factor> class_factors;
        std::vector<shell> shells;
        std::vector<shell> wyvern_fires;
        std::vector<ammo> ammo_kinds;
        std::vector<arrow> arrows;
        std::vector<int> arrow_poison; // by the kind of a shot
        std::vector<icon> icons; // the 36 of read_icons, the 3 of read_status_icons, the note, item_<n> for every icon an item has, then monster_<n>
        std::vector<item_look> item_looks; // index as item_names
        std::vector<item_record> item_records; // index as item_names
        save_cipher save;

        const std::string& item(int index) const;
        const std::string& skill(int number) const;
    };

    // the steps of a piece from its seven upgrade thresholds, invalid_argument when they fall or a price is no zenny amount
    std::vector<upgrade_step> upgrade_steps(std::uint32_t price, const std::array<int, 7>& thresholds, const std::array<upgrade_class, 7>& classes);

    // The rule of a recipe record. Marks the key materials by the four marks of the record, runtime_error when they do not fit the rule.
    recipe_rule mark_keys(recipe& materials, int rule, const std::array<int, 4>& marks);

    // a material called "... Ticket" marks the recipe as the ticket variant of the same piece
    bool is_ticket(const std::string& item_name);

    // everything but the fights of the monsters, which take most of the time
    data read_tables(const iso::iso_image& image);

    // Lets every large monster of the quests go its way for a while. Throws reading_stopped when the watch asks it to stop.
    void read_routes(const iso::iso_image& image, data& tables, const motion_watch& watch);

    // throws reading_stopped when the watch asks it to stop
    data read(const iso::iso_image& image, const motion_watch& watch = {});
}

#endif //MHFU_ASS_DB_GAME_DATA_H
