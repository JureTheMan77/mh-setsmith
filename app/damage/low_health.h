//
// Adrenaline +2 and Emboldened: whoever wears them is taken to fight with at most 40% of the health.
//

#ifndef MHFU_APP_LOW_HEALTH_H
#define MHFU_APP_LOW_HEALTH_H

#include <set>

#include "attacker.h"

namespace user_data {
    inline constexpr float low_health_attack = 1.3F; // a test holds it against the CODE_VALUE

    [[nodiscard]] bool fights_at_low_health(const std::set<int>& thresholds);

    // the attack as the skills raise it, after Attack Up, the spirit gauge and the songs
    [[nodiscard]] int raised_by_low_health(int attack, const std::set<int>& thresholds);

    [[nodiscard]] int attack_in_fight(const attacker& weapon);
} // user_data

#endif //MHFU_APP_LOW_HEALTH_H
