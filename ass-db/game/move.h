//
// A move of a weapon class with its timing. Every time is in units from the start of the move, 60 in a second.
//

#ifndef MHFU_ASS_DB_MOVE_H
#define MHFU_ASS_DB_MOVE_H

#include <optional>
#include <string>
#include <vector>

namespace game {
    enum class hit_kind { blade, shell, wyvern, reload };

    struct move_hit {
        hit_kind kind;
        int at;
        int power; // in percent of the attack, 0 for all but the blade
        int freeze; // how many frames a good hit holds the animation, half of it
        int spirit; // what it adds to the gauge of a long sword
        int factor; // of the sharpness, in percent, above 100 for a charged slash
        bool well_timed; // whether the swing has a good part, 0x09C3E970 picks the row of 0x09CF4638 by it
        int stun{}; // before the part of the monster
        std::optional<int> top{}; // how high above the ground the blade gets, only for one
    };

    struct move_next {
        std::string name;
        int at;
        int charge; // frames of charging counted from at, a skill can shorten them
        int spirit_from; // the gauge it needs, 0 to 100
        int spirit_to;
    };

    struct move {
        int weapon_class; // as in weapon::weapon_class
        std::string name; // unique within the class
        std::string label; // as the window shows it
        int length;
        int spirit; // what it takes from the gauge
        bool bounces;
        std::vector<move_hit> hits;
        std::vector<move_next> next;
    };
}

#endif //MHFU_ASS_DB_MOVE_H
