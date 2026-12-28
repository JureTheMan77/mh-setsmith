//
// The hit to wake a sleeping monster with.
//

#ifndef MHFU_APP_STRONGEST_HIT_H
#define MHFU_APP_STRONGEST_HIT_H

#include "attacker.h"
#include "move_book.h"
#include "option_rates.h"
#include "target_part.h"

namespace user_data {
    // Of a blade with its best colour. The move begins at the idle stance, charging and what the hunter would do in that time count, rate is that in a frame.
    [[nodiscard]] strong_hit strongest_hit(const attacker& weapon, const target_part& part, const move_book& book, double rate);

    // how much more the first hit gains than the usual attacks
    [[nodiscard]] double gain_of(const strong_hit& one, const move_book& book, double rate);
} // user_data

#endif //MHFU_APP_STRONGEST_HIT_H
