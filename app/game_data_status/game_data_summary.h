//
// the state of the game data file and, when it is ready, how much it holds
//

#ifndef MHFU_APP_GAME_DATA_SUMMARY_H
#define MHFU_APP_GAME_DATA_SUMMARY_H
#include <optional>
#include <utility>

#include "game_data_state.h"
#include "notices/problem.h"

namespace game_data_status {
    class game_data_summary {
    private:
        game_data_state state;
        // why the file is unreadable, only then
        std::optional<notices::problem> problem;
        // what PRAGMA user_version holds, 0 when the file could not be read
        int schema_version;
        // the counts are 0 unless the state is ready
        int armor_pieces;
        int decorations;
        int weapons;
        int skills;

    public:
        game_data_summary(const game_data_state state, std::optional<notices::problem> problem, const int schema_version, const int armor_pieces, const int decorations,
                          const int weapons, const int skills)
            : state(state), problem(std::move(problem)), schema_version(schema_version), armor_pieces(armor_pieces), decorations(decorations), weapons(weapons), skills(skills) {
        }

        [[nodiscard]] game_data_state get_state() const {
            return state;
        }

        [[nodiscard]] const std::optional<notices::problem>& get_problem() const {
            return problem;
        }

        [[nodiscard]] int get_schema_version() const {
            return schema_version;
        }

        [[nodiscard]] int get_armor_pieces() const {
            return armor_pieces;
        }

        [[nodiscard]] int get_decorations() const {
            return decorations;
        }

        [[nodiscard]] int get_weapons() const {
            return weapons;
        }

        [[nodiscard]] int get_skills() const {
            return skills;
        }
    };
}

#endif //MHFU_APP_GAME_DATA_SUMMARY_H
