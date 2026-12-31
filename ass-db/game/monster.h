//
// A large monster: what its parts let through and how poison works on it.
//

#ifndef MHFU_ASS_DB_MONSTER_H
#define MHFU_ASS_DB_MONSTER_H

#include <array>
#include <optional>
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
        int stun;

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

    // what the damage builds up, times in frames
    struct monster_rage {
        int threshold;
        int length;
        double defence; // the part of every hit that counts then
        std::array<double, 11> factors; // of the damage that counts towards the threshold, at full health, above 90 percent, above 80 and so on
        double attack = 1; // times the might of its attacks then

        bool operator==(const monster_rage&) const = default;
    };

    // a sphere from one point to another, the same one twice when it does not stretch
    struct body_sphere {
        int part; // of the resistances
        int counted; // the part whose health its damage wears down, the game counts these in another way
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

    // what reaches a hunter that attacks a part from beside it or from far away, and how often
    struct attack_contact {
        int part;
        int kind; // as of monster_attack
        int push;
        bool needs_guard_inc;
        int frames; // it lasts
        std::optional<int> away; // to the nearest place that it does not reach
        double count; // in five minutes
        double might = 0; // the health it takes from a hunter without defence, before the rank and the rage, the mean of the equal ones

        bool operator==(const attack_contact&) const = default;
    };

    struct fight_contacts {
        bool hard; // in the quests that make it fight harder
        bool enraged;
        bool far; // of a hunter that shoots, the others stand beside it
        std::vector<attack_contact> contacts;

        bool operator==(const fight_contacts&) const = default;
    };

    enum class status { paralysis, stun, sleep };

    // what builds up until the monster stops, times in frames
    struct monster_status {
        status kind;
        int threshold;
        int drain_frames;
        int drain;
        int growth; // of the threshold after each time
        int length{}; // measured, the record of the game says less for many
        double raised{}; // the part of the length when raw damage counts more
        std::vector<body_stance> stances{};

        bool operator==(const monster_status&) const = default;
    };

    // what a monster does when the health of a part runs out, not the first time, which is only a flinch for many
    struct part_break {
        int part; // body_sphere::counted
        int health; // before the rank of the quest
        int frames; // until it goes on
        std::vector<body_stance> stances;

        bool operator==(const part_break&) const = default;
    };

    struct monster_rank {
        int rank; // 1 low, 2 high, 3 G
        double damage; // the part of every hit that counts
        double part_health; // times the health of a part, in damage before that part of it is taken
        int health;
        int quest_frames; // most of its quests give so much time
        bool hard; // most of its quests make it fight in another way
        double attack = 1; // times the might of its attacks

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
        std::vector<body_stance> angry_stances{}; // empty for a monster that dies before it gets angry
        std::vector<body_stance> hard_angry_stances{};
        std::vector<fight_contacts> contacts{}; // no hard ones and no enraged ones where there are no such stances
        std::vector<monster_rank> ranks{}; // the ones it is hunted in
        std::vector<part_break> breaks{}; // only the parts that make it react
        std::vector<monster_status> statuses{};
        std::optional<monster_rage> rage{};
        bool fought = false; // before it the body, the stances, the contacts, the breaks and the lengths of the statuses are not known

        bool operator==(const monster&) const = default;
    };
}

#endif //MHFU_ASS_DB_MONSTER_H
