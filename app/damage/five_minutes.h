//
// Five minutes of attacks without a break on the part of the monster that takes the most.
//

#ifndef MHFU_APP_FIVE_MINUTES_H
#define MHFU_APP_FIVE_MINUTES_H

#include "attacker.h"
#include "damage_result.h"
#include "move_book.h"
#include "target.h"

namespace user_data {
    // The best colour is used up, then the blade is sharpened. A blade with nothing but red is not.
    // Bows and bowguns shoot as bow_shots.h and bowgun_shots.h say.
    [[nodiscard]] damage_result five_minutes(const attacker& weapon, const target& monster, const move_book& book);
} // user_data

#endif //MHFU_APP_FIVE_MINUTES_H
