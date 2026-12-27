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
    // blade_minutes.h, bow_shots.h and bowgun_shots.h say how each kind of weapon fights
    [[nodiscard]] damage_result five_minutes(const attacker& weapon, const target& monster, const move_book& book);
} // user_data

#endif //MHFU_APP_FIVE_MINUTES_H
