#include "stamina.h"

#include "threshold_ids.h"

namespace user_data {
    double drained_stamina(const attacker& weapon, const double each_frame) {
        return each_frame * (weapon.has(threshold_ids::runner) ? 0.5 : 1) * (weapon.has(threshold_ids::flat_footed) ? 1.2 : 1);
    }
} // user_data
