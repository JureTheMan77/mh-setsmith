//
// How much a hit or a shell takes from the sharpness.
//

#ifndef MHFU_APP_BLADE_WEAR_H
#define MHFU_APP_BLADE_WEAR_H

#include "attacker.h"
#include "move_book.h"

namespace user_data {
    // what is left of the wear with Sharp Sword or Blunt, whole numbers as in the game and never nothing
    [[nodiscard]] int worn(const attacker& weapon, int amount);

    // of a hit with this effect, on average
    [[nodiscard]] double wear_of_hit(const attacker& weapon, double effect, const move_book& book);

    // of the bar by a whetstone
    [[nodiscard]] int restored_by_whetstone(const attacker& weapon, const move_book& book);
} // user_data

#endif //MHFU_APP_BLADE_WEAR_H
