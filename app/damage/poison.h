//
// What the poison does to a monster in the five minutes.
//

#ifndef MHFU_APP_POISON_H
#define MHFU_APP_POISON_H

#include <vector>

#include "monster_poison.h"
#include "poison_dose.h"

namespace user_data {
    // no doses do more
    [[nodiscard]] double most_poison(const monster_poison& poison);

    // the doses in the order they come
    [[nodiscard]] double poison_damage(const monster_poison& poison, const std::vector<poison_dose>& doses);
} // user_data

#endif //MHFU_APP_POISON_H
