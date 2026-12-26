//
// The poison of a blade.
//

#ifndef MHFU_APP_BLADE_POISON_H
#define MHFU_APP_BLADE_POISON_H

#include <vector>

#include "attacker.h"
#include "hit_run.h"
#include "poison_dose.h"

namespace user_data {
    // every third hit poisons, of two swords only the one with the poison; none without it
    [[nodiscard]] std::vector<poison_dose> blade_doses(const attacker& weapon, const std::vector<hit_run>& runs);
} // user_data

#endif //MHFU_APP_BLADE_POISON_H
