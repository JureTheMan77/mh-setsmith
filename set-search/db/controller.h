//
// Created by jure on 20. 02. 26.
//

#ifndef MHFU_SET_SEARCH_CONTROLLER_H
#define MHFU_SET_SEARCH_CONTROLLER_H
#include <optional>
#include <string>

#include "common/sqlite_database.h"
#include "../data_structures/game_data.h"
#include "../data_structures/recipe_book.h"
#include "../data_structures/armor_costs.h"
#include "../data_structures/decoration_costs.h"
#include "../data_structures/felyne_quest.h"
#include "../data_structures/weapon_tree.h"

namespace db {
    class controller {
    public:
        // stops when the file was written by a setsmith-import of another structure, before any query fails on a missing column
        static void require_current_schema(const common::sqlite_database& database);

        // everything the search reads, one query per table, once per run
        [[nodiscard]] static data_structures::game_data load_game_data(const common::sqlite_database& database);

        // item names and every recipe of pieces and decorations, for the exclusions by material
        [[nodiscard]] static data_structures::recipe_book load_recipe_book(const common::sqlite_database& database);

        // the Felyne offers one list by the hunter's progress, from 0 to this
        static constexpr int highest_felyne_stage = 3;

        // every weapon with its upgrades and materials, and what the Felyne sells in this stage
        [[nodiscard]] static data_structures::weapon_tree load_weapon_tree(const common::sqlite_database& database, int felyne_stage);

        // prices, recipes and upgrade steps of every armor piece, and what the Felyne sells to a hunter of this sex in this stage
        [[nodiscard]] static data_structures::armor_costs load_armor_costs(const common::sqlite_database& database, bool female, int felyne_stage);

        // the recipes of every decoration with amounts and the item prices
        [[nodiscard]] static data_structures::decoration_costs load_decoration_costs(const common::sqlite_database& database);
        // the quest that opens this stage of the Felyne, nothing for stage 0, which needs none
        [[nodiscard]] static std::optional<data_structures::felyne_quest> load_felyne_quest(const common::sqlite_database& database, int felyne_stage);
        // the names of the pieces a new search leaves out, by name
        [[nodiscard]] static std::vector<std::string> load_default_excluded_pieces(const common::sqlite_database& database);
    };
}

#endif //MHFU_SET_SEARCH_CONTROLLER_H
