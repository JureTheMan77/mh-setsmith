//
// What the poison does to a monster in the five minutes.
//

#ifndef MHFU_APP_POISON_H
#define MHFU_APP_POISON_H

#include "dose_rate.h"
#include "monster_poison.h"

namespace user_data {
    // with doses that come evenly, as in a fight_course
    [[nodiscard]] double poison_damage(const monster_poison& poison, const dose_rate& doses);

    // The same, but what the end cuts off counts by its part: every stronger dose is worth more.
    [[nodiscard]] double even_poison(const monster_poison& poison, const dose_rate& doses);
} // user_data

#endif //MHFU_APP_POISON_H
