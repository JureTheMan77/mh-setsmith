//
// The game data the window searches in, loaded as the command line loads it
//

#ifndef MHFU_APP_LOADED_GAME_H
#define MHFU_APP_LOADED_GAME_H

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "data_structures/armor_costs.h"
#include "data_structures/decoration.h"
#include "data_structures/decoration_costs.h"
#include "data_structures/game_data.h"
#include "data_structures/recipe_book.h"
#include "damage/move_book.h"
#include "damage/monster_list.h"
#include "damage/target.h"
#include "item_combinations.h"
#include "description_book.h"
#include "data_structures/weapon_tree.h"
#include "icon_image.h"
#include "material_entry.h"
#include "save_cipher_data.h"
#include "smithy_book.h"
#include "user_data/hunted_monster.h"
#include "weapon_stats.h"

namespace user_data {
    class loaded_game {
    private:
        //// these fields cannot be changed
        data_structures::game_data data;
        data_structures::recipe_book recipes;
        data_structures::weapon_tree weapons;
        data_structures::armor_costs male_armor_costs;
        data_structures::armor_costs female_armor_costs;
        data_structures::decoration_costs decoration_costs;
        std::map<int, data_structures::decoration> decoration_lookup;
        std::map<int, int> rarities;
        std::vector<std::string> default_excluded_pieces;
        std::vector<icon_image> icons;
        std::map<int, int> decoration_colours;
        std::map<int, int> weapon_rarities;
        std::map<int, weapon_stats> weapon_properties;
        save_cipher_data save_cipher;
        std::vector<material_entry> materials;
        std::map<std::pair<int, int>, int> pieces_by_game_index; // (type, game index) -> piece id
        std::map<std::pair<bool, int>, int> weapons_by_game_index; // (ranged, game index) -> weapon id
        std::map<int, int> piece_game_indexes; // piece id -> lowest game index
        std::map<int, int> weapon_game_indexes; // weapon id -> game index
        std::map<int, long> piece_orders;
        std::map<int, long> weapon_orders;
        std::map<int, int> highest_levels; // piece id -> highest stored upgrade level
        std::map<int, std::string> item_names;
        std::map<int, std::pair<int, int>> item_looks; // icon, colour
        smithy_book smithy;
        item_combinations combinations;
        description_book descriptions;
        std::map<std::pair<int, bool>, int> felyne_stages; // (piece id, female) -> lowest stage
        std::map<int, std::string> quest_names;
        std::map<int, int> note_colours;
        move_book moves;
        std::shared_ptr<const monster_list> monsters;
        ////

        loaded_game(data_structures::game_data data, data_structures::recipe_book recipes, data_structures::weapon_tree weapons, data_structures::armor_costs male_armor_costs,
                    data_structures::armor_costs female_armor_costs, data_structures::decoration_costs decoration_costs, std::vector<std::string> default_excluded_pieces);

    public:
        // read only, checks the schema version, the file is closed when this returns
        [[nodiscard]] static loaded_game load(const std::filesystem::path& file);

        [[nodiscard]] const data_structures::game_data& get_data() const {
            return data;
        }

        [[nodiscard]] const data_structures::recipe_book& get_recipes() const {
            return recipes;
        }

        [[nodiscard]] const data_structures::weapon_tree& get_weapons() const {
            return weapons;
        }

        // with everything the Felyne ever sells
        [[nodiscard]] const data_structures::armor_costs& get_armor_costs(const bool female) const {
            return female ? female_armor_costs : male_armor_costs;
        }

        [[nodiscard]] const data_structures::decoration_costs& get_decoration_costs() const {
            return decoration_costs;
        }

        // every decoration by id, for armor_set::to_string
        [[nodiscard]] const std::map<int, data_structures::decoration>& get_decoration_lookup() const {
            return decoration_lookup;
        }

        // the pieces a new search leaves out
        [[nodiscard]] const std::vector<std::string>& get_default_excluded_pieces() const {
            return default_excluded_pieces;
        }

        // 0 for a piece the data does not have
        [[nodiscard]] int rarity_of(int piece_id) const;

        // the icons setsmith-import cut from the game
        [[nodiscard]] const std::vector<icon_image>& get_icons() const {
            return icons;
        }

        // 0xRRGGBB of the decoration's icon, nothing for an unknown decoration
        [[nodiscard]] std::optional<int> decoration_colour_of(int decoration_id) const;

        // 0 for a weapon the data does not have
        [[nodiscard]] int weapon_rarity_of(int weapon_id) const;

        // what the weapon adds to the defence of the hunter, 0 without a weapon or for one the data does not have
        [[nodiscard]] int weapon_defence_of(std::optional<int> weapon_id) const;

        // A hunter without any armor has defence 1. The game counts it in Status, so every defence the window shows does too.
        static constexpr int HUNTER_DEFENCE = 1;

        // what the game adds to the defence of the armor: the hunter's own and that of the weapon, if any
        [[nodiscard]] int defence_beside_armor(std::optional<int> weapon_id) const;
        [[nodiscard]] int defence_beside_armor(const std::string& weapon_name) const;

        // out_of_range for a weapon the data does not have
        [[nodiscard]] const weapon_stats& weapon_stats_of(int weapon_id) const;

        [[nodiscard]] const save_cipher_data& get_save_cipher() const {
            return save_cipher;
        }

        // every item a recipe or an armor upgrade needs, by item id
        [[nodiscard]] const std::vector<material_entry>& get_materials() const {
            return materials;
        }

        // the piece id of an armor record of the game
        [[nodiscard]] std::optional<int> piece_of_game_index(int type, int game_index) const;

        // the weapon id of a weapon record of the game
        [[nodiscard]] std::optional<int> weapon_of_game_index(bool ranged, int game_index) const;

        // where the item box of the game sorts gear, a larger number comes later: the pieces by type, the weapons by class
        [[nodiscard]] std::optional<long> piece_order(int piece_id) const;
        [[nodiscard]] std::optional<long> weapon_order(int weapon_id) const;

        // the lowest game index of the piece
        [[nodiscard]] std::optional<int> piece_game_index(int piece_id) const;

        [[nodiscard]] std::optional<int> weapon_game_index(int weapon_id) const;

        // the highest upgrade level the save can hold, the game shows one more; 0 for an unknown piece
        [[nodiscard]] int highest_level_of(int piece_id) const;

        [[nodiscard]] std::optional<std::string> item_name(int item_id) const;

        // every item by id, also those the game only fills its table with
        [[nodiscard]] const std::map<int, std::string>& get_item_names() const {
            return item_names;
        }

        // by its whole name
        [[nodiscard]] std::optional<int> find_item(const std::string& name) const;

        // icon number and colour 0xRRGGBB
        [[nodiscard]] std::optional<std::pair<int, int>> item_look(int item_id) const;

        [[nodiscard]] const smithy_book& get_smithy() const {
            return smithy;
        }

        [[nodiscard]] const item_combinations& get_combinations() const {
            return combinations;
        }

        [[nodiscard]] const description_book& get_descriptions() const {
            return descriptions;
        }

        // the lowest stage at which the Felyne beside the smithy sells the piece, nothing when never
        [[nodiscard]] std::optional<int> felyne_stage_of(int piece_id, bool female) const;

        [[nodiscard]] std::optional<std::string> quest_name(int quest_id) const;

        // 0xRRGGBB of the notes of the hunting horns, by the id of NOTE
        [[nodiscard]] const std::map<int, int>& get_note_colours() const {
            return note_colours;
        }

        // what the damage is counted with
        [[nodiscard]] const move_book& get_moves() const {
            return moves;
        }

        // the large monsters by name
        [[nodiscard]] const std::vector<target>& get_monsters() const {
            return monsters->get();
        }

        // target::none() without a name or for one the data does not have
        [[nodiscard]] const target& monster_named(const std::optional<std::string>& name) const {
            return monsters->named(name);
        }

        // in the closest rank it is hunted in
        [[nodiscard]] target target_of(const hunted_monster& one) const {
            return monsters->target_of(one);
        }

        // as it was when the game was loaded, the fights may be finished later
        [[nodiscard]] const std::shared_ptr<const monster_list>& get_monster_list() const {
            return monsters;
        }
    };
} // user_data

#endif //MHFU_APP_LOADED_GAME_H
