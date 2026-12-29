//
// The shells of the Gunlances, the ammo of the bowguns and the arrows and coatings of the bows.
//

#ifndef MHFU_ASS_DB_SHOT_H
#define MHFU_ASS_DB_SHOT_H

#include <optional>
#include <string>
#include <vector>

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

    // what happens to a shot when it hits
    enum class flight_kind {
        ends,
        goes_through, // slower than before
        bounces, // off the sphere it hit
        bursts // it never touches the monster, balls that grow with the distance do
    };

    // how a shot flies, times in frames, distances in the units of the game
    struct flight {
        flight_kind kind;
        int most_hits;
        double speed;
        double speed_spread; // times a number from 0 to 1 it is added, 0x09B6AD40
        double slowed; // the speed after a hit times this
        std::vector<int> ranges; // the last frame of each range, with one range the power never changes
        // what is added to the speed in every frame, 0x09B6CD38 and 0x09B89DEC
        double fall; // down
        double fall_spread; // times a number from 0 to 1 it is added to that, one for the whole way
        int fall_after; // the first frame it falls in
        double lift; // up: times the speed along the ground and a number from 0 to 1, a new one in every frame
        double sway; // to the side in some of the first frames: times a number from -0.5 to 0.5
    };

    struct ammo {
        int id;
        std::string name;
        int power; // percent of the attack for each hit
        std::optional<attribute_kind> kind;
        int value;
        bool by_attack; // value is percent of the attack
        flight way;
        std::optional<int> carried; // none for as many as you like
        int recoil;
        int reload;
        int blast_power; // of one explosion, the hide of the monster does not matter
        int blast_fire;
        int blasts;
        double blast_radius;
        int blast_stun; // of one explosion, before the part of the monster
    };

    // one of the arrows a shot is made of
    struct arrow {
        int shot_kind;
        int position;
        int power; // percent of the attack for each hit
        double angle; // in degrees to the side
        flight way;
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
