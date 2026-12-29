#include "low_health.h"

#include "threshold_ids.h"

namespace user_data {
    bool fights_at_low_health(const std::set<int>& thresholds) {
        return thresholds.contains(threshold_ids::adrenaline_2) || thresholds.contains(threshold_ids::emboldened);
    }

    // 0x088DB81C, both together raise it once
    int raised_by_low_health(const int attack, const std::set<int>& thresholds) {
        return fights_at_low_health(thresholds) ? static_cast<int>(static_cast<float>(attack) * low_health_attack) : attack;
    }

    int attack_in_fight(const attacker& weapon) {
        return raised_by_low_health(weapon.get_attack(), weapon.get_thresholds());
    }
} // user_data
