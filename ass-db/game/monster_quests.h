//
// What the quests make of a monster: where it lives and how strong it is in every rank.
//

#ifndef MHFU_ASS_DB_MONSTER_QUESTS_H
#define MHFU_ASS_DB_MONSTER_QUESTS_H

#include <cstddef>
#include <string>
#include <vector>

#include "loaded_module.h"
#include "monster.h"
#include "quest_content.h"

namespace game {
    struct monster_place {
        int map;
        int area;
        std::string record; // as the game hands it over to make the monster
    };

    constexpr std::size_t most_places = 4;

    // where most of the quests with a rank put it, the usual one first
    [[nodiscard]] std::vector<monster_place> places_of(const std::vector<quest_content>& quests, int kind);

    // of a monster in a quest, by the stage of the quest and the row of the monster
    [[nodiscard]] int health_in(const loaded_module& task, int stage, int row, int kind);

    // the ranks it is hunted in, the values are the median of the quests
    [[nodiscard]] std::vector<monster_rank> ranks_of(const loaded_module& task, const std::vector<quest_content>& quests, int kind);
}

#endif //MHFU_ASS_DB_MONSTER_QUESTS_H
