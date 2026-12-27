//
// The shells of the Gunlances, the ammo of the bowguns and the arrows and coatings of the bows.
//

#ifndef MHFU_ASS_DB_SHOT_H
#define MHFU_ASS_DB_SHOT_H

#include <optional>
#include <string>

#include "attribute_kind.h"

namespace game {
    // in percent, how a blade class hits with each of its two damage types
    struct class_factor {
        int weapon_class;
        int cut;
        int impact;
    };

    struct shell {
        int row;
        int power;
        int fire;
    };

    struct ammo {
        int id;
        std::string name;
        int power; // percent of the attack for each hit
        std::optional<attribute_kind> kind;
        int value;
        bool by_attack; // value is percent of the attack
        int most_hits;
        bool ricochets; // thrown back by the part it hits, so the other hits can miss
        std::optional<int> carried; // none for as many as you like
        int recoil;
        int reload;
        bool critical_distance; // hits harder from the right distance
        int blast_power; // of one explosion, the hide of the monster does not matter
        int blast_fire;
        int blasts;
    };

    // one of the arrows a shot is made of
    struct arrow {
        int shot_kind;
        int position;
        int power; // percent of the attack for each hit
        int most_hits;
    };

    struct loaded_ammo {
        int ammo;
        int clip;
        bool from_skill; // only with a skill that adds it
    };

    struct rapid_fire {
        int ammo;
        int shots;
        double factor;
        int pace; // 0 to 3, picks the animations
    };

    enum class coating_kind { power, poison, paralysis, sleep, close_range, paint };

    struct coating {
        coating_kind kind;
        bool improved; // the bow raises the status
    };
}

#endif //MHFU_ASS_DB_SHOT_H
