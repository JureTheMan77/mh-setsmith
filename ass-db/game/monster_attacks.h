//
// An attack of a monster while it can hit, and whether it reaches a hunter.
//

#ifndef MHFU_ASS_DB_MONSTER_ATTACKS_H
#define MHFU_ASS_DB_MONSTER_ATTACKS_H

#include <vector>

#include "monster.h"

namespace game {
    // everything within the radius of the line between the two, which are the same for a ball
    struct attack_shape {
        point from;
        point to;
        double radius;
    };

    struct monster_attack {
        int number; // the same for all of its frames
        int kind; // what it does to the hunter: 1 to 4 and 0x12 a blow, 5 to 7 wind, 0x13 and 0x14 a quake, from 0x16 on a roar
        int might;
        int push; // against a shield
        bool needs_guard_inc;
        std::vector<attack_shape> shapes;
    };

    // whether it hits a hunter that stands there, ground is the height under the feet
    [[nodiscard]] bool touches(const monster_attack& attack, double x, double z, double ground);
}

#endif //MHFU_ASS_DB_MONSTER_ATTACKS_H
