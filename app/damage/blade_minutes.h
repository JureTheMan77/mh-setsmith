//
// Five minutes of attacks with a blade on the part of the monster that takes the most.
//

#ifndef MHFU_APP_BLADE_MINUTES_H
#define MHFU_APP_BLADE_MINUTES_H

#include "attacker.h"
#include "damage_result.h"
#include "move_book.h"
#include "target.h"

namespace user_data {
    // Sharpened when that does the most, at most as often as the hunter carries whetstones. A blade with nothing but red is not.
    // invalid_argument for a monster without parts
    [[nodiscard]] damage_result blade_minutes(const attacker& weapon, const target& monster, const move_book& book);
} // user_data

#endif //MHFU_APP_BLADE_MINUTES_H
