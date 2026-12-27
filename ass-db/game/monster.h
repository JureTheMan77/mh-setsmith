//
// A large monster: what its parts let through and how poison works on it.
//

#ifndef MHFU_ASS_DB_MONSTER_H
#define MHFU_ASS_DB_MONSTER_H

#include <array>
#include <string>
#include <vector>

namespace game {
    using point = std::array<double, 3>;

    // all in percent
    struct monster_part {
        int cut;
        int impact;
        int shot;
        int fire;
        int water;
        int ice;
        int thunder;
        int dragon;

        bool operator==(const monster_part&) const = default;
    };

    // times in frames
    struct monster_poison {
        int threshold; // -1 when nothing poisons it
        int drain_frames;
        int drain;
        int tick_damage;
        int length;
        int tick_frames;
        int growth; // of the threshold after each poisoning

        bool operator==(const monster_poison&) const = default;
    };

    // a sphere from one point to another, the same one twice when it does not stretch
    struct body_sphere {
        int part;
        double radius;
        point from;
        point to;
    };

    struct monster {
        int kind; // as the game counts them
        std::string name;
        std::vector<monster_part> parts;
        monster_poison poison;
        int icon; // the cell of the picture in the monster list
        std::vector<body_sphere> body{}; // in the order the game tries them
    };
}

#endif //MHFU_ASS_DB_MONSTER_H
