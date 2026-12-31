//
// Everything a hunter meets in the quests, large and small, as the reference tells of it. The fights know only the large ones, as monster.
//

#ifndef MHFU_ASS_DB_CREATURE_H
#define MHFU_ASS_DB_CREATURE_H

#include <optional>
#include <string>
#include <vector>

#include "chance_list.h"
#include "monster.h"
#include "quest.h"

namespace game {
    struct creature_part {
        int number; // MONSTER_PART.POSITION of a large one
        monster_part lets_through;
    };

    struct creature {
        int kind; // as the game counts them
        std::string name;
        bool large;
        int icon; // the cell of the picture in the monster list
        std::vector<creature_part> parts; // only the ones that can be hit
        monster_poison poison;
        std::vector<monster_status> statuses;
    };

    enum class carve_place { body, tail, dropped };

    struct carve {
        int kind;
        guide_rank rank;
        carve_place place;
        int times;
        chance_list list;
    };

    // for a capture or a broken part
    struct creature_reward {
        int kind;
        guide_rank rank;
        std::optional<int> broken; // which of the breaks of the kind, nothing for a capture
        std::optional<int> part; // creature_part::number, nothing for a capture
        chance_list list;
    };
}

#endif //MHFU_ASS_DB_CREATURE_H
