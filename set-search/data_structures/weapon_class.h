//
// the class of a weapon, with the numbers the game uses
//

#ifndef MHFU_SET_SEARCH_WEAPON_CLASS_H
#define MHFU_SET_SEARCH_WEAPON_CLASS_H

namespace data_structures {
    enum class weapon_class {
        great_sword = 0,
        heavy_bowgun = 1,
        hammer = 2,
        lance = 3,
        sword_and_shield = 4,
        light_bowgun = 5,
        dual_blades = 6,
        long_sword = 7,
        hunting_horn = 8,
        gunlance = 9,
        bow = 10
    };

    [[nodiscard]] constexpr bool is_bowgun(const weapon_class kind) {
        return kind == weapon_class::light_bowgun || kind == weapon_class::heavy_bowgun;
    }
} // data_structures

#endif //MHFU_SET_SEARCH_WEAPON_CLASS_H
