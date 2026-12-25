//
// Created by jure on 20. 02. 26.
//

#ifndef MHFU_SET_SEARCH_COMMANDS_H
#define MHFU_SET_SEARCH_COMMANDS_H
#include <string>
#include <string_view>

namespace db {
    class commands {
    private:
        // the embedded text, or the file of the same name in SETSMITH_SQL_DIR when that variable is set
        static std::string text(const std::string& file_name, std::string_view embedded);

    public:
        // each reads a whole table at once, the caller keeps the result
        static std::string all_armor_pieces();
        static std::string all_decorations();
        static std::string all_skills();
        static std::string all_skill_thresholds();
        static std::string all_armor_piece_skills();
        static std::string all_decoration_skills();
        static std::string all_weapons();
        static std::string all_weapon_upgrades();
        static std::string all_weapon_materials();
        static std::string all_items();
        static std::string all_armor_piece_recipes();
        static std::string all_decoration_recipes();
        static std::string all_armor_prices();
        static std::string all_armor_piece_amounts();
        static std::string all_decoration_amounts();
        static std::string all_decoration_prices();
        static std::string all_armor_upgrades();
        static std::string all_felyne_armor();
        static std::string all_felyne_weapons();
        static std::string all_weapon_draws();
        static std::string quest_name();
        static std::string default_excluded_pieces();
    };
} // db

#endif //MHFU_SET_SEARCH_COMMANDS_H
