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

    // what a hit has to be
    enum class attack_kind { cut, impact, fire, water, thunder, ice, dragon };

    struct creature_break {
        std::optional<int> number; // which of the breaks of the kind, nothing for a tail the quest pays nothing for
        int part; // creature_part::number
        int times; // its health has to run out
        std::vector<attack_kind> needs{}; // all of it in one hit
        std::optional<int> below{}; // percent of the health of the monster
        bool all_of_them = false; // both claws or all legs
        bool falls_off = false;

        bool operator==(const creature_break&) const = default;
    };

    struct creature {
        int kind; // as the game counts them
        std::string name;
        bool large;
        int icon; // the cell of the picture in the monster list
        std::string type; // as the monster list calls it
        std::vector<creature_part> parts; // only the ones that can be hit
        monster_poison poison;
        std::vector<monster_status> statuses;
        std::vector<creature_break> breaks{};
        int fighter = 0; // the monster whose fights are its own too, 0 for a small one
    };

    // the back while it lives, the body also while it plays dead
    enum class carve_place { body, tail, back, feigned, dropped };

    struct carve {
        int kind;
        guide_rank rank;
        carve_place place;
        int times;
        chance_list list;
        int number = 0; // of the things it drops, from 1; 0 for the only one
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
