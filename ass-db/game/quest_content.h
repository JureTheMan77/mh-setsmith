//
// The file of a quest: its rank and which monsters stand where. The game keeps these files locked.
//

#ifndef MHFU_ASS_DB_QUEST_CONTENT_H
#define MHFU_ASS_DB_QUEST_CONTENT_H

#include <cstddef>
#include <string>
#include <vector>

#include "loaded_module.h"

namespace game {
    // the training and the quests that only introduce something
    constexpr int no_rank = 0;

    struct placed_monster {
        int kind;
        int row; // of the table with its strength
        int area;
        std::string record; // as the game hands it over to make the monster
    };

    struct quest_content {
        int id;
        int rank; // 1 low, 2 high, 3 G
        int stage; // of the table with the strength of the monsters
        bool hard; // some monsters fight in another way
        int map;
        int frames; // until it is lost
        std::vector<placed_monster> monsters;
    };

    // the monsters of an open file, runtime_error when it is cut off
    [[nodiscard]] std::vector<placed_monster> large_monsters_in(const std::string& open);
    [[nodiscard]] std::vector<placed_monster> small_monsters_in(const std::string& open);
    [[nodiscard]] int stage_in(const std::string& open);

    // Every function throws runtime_error with the number of the quest when something does not add up.
    [[nodiscard]] std::size_t quest_subfile_of(const loaded_module& eboot, int id);
    // the file without its lock
    [[nodiscard]] std::string open_quest(const loaded_module& eboot, int id, const std::string& locked);
    [[nodiscard]] quest_content read_quest(const loaded_module& eboot, int id, const std::string& locked);
}

#endif //MHFU_ASS_DB_QUEST_CONTENT_H
