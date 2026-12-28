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

        bool operator==(const body_sphere&) const = default;
    };

    // the low end of a part that is not there or under the ground
    constexpr int out_of_reach = 9999;

    // where the parts were for some time of a fight
    struct body_stance {
        int frames;
        bool near; // a hunter that runs after it can touch it
        std::array<int, 7> low; // above the ground, by part

        bool operator==(const body_stance&) const = default;
    };

    // what a monster does when the health of a part runs out, not the first time, which is only a flinch for many
    struct part_break {
        int part;
        int health; // before the rank of the quest
        int frames; // until it goes on
        std::vector<body_stance> stances;

        bool operator==(const part_break&) const = default;
    };

    struct monster_rank {
        int rank; // 1 low, 2 high, 3 G
        double damage; // the part of every hit that counts
        double part_health; // times the health of a part, in damage before that part of it is taken
        bool hard; // most of its quests make it fight in another way

        bool operator==(const monster_rank&) const = default;
    };

    struct monster {
        int kind; // as the game counts them
        std::string name;
        std::vector<monster_part> parts;
        monster_poison poison;
        int icon; // the cell of the picture in the monster list
        std::vector<body_sphere> body{}; // in the order the game tries them
        std::vector<body_stance> stances{}; // of a usual fight
        std::vector<body_stance> hard_stances{}; // in the quests that make it fight harder, all of G rank, empty for the ones that do not care
        std::vector<monster_rank> ranks{}; // the ones it is hunted in
        std::vector<part_break> breaks{}; // only the parts that make it react

        bool operator==(const monster&) const = default;
    };
}

#endif //MHFU_ASS_DB_MONSTER_H
