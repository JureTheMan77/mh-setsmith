//
// Dual blades: the demon mode until the stamina is gone, then attacks without it until the stamina is back.
//

#ifndef MHFU_APP_DUAL_BLADES_PLAN_H
#define MHFU_APP_DUAL_BLADES_PLAN_H

#include "fight_plan.h"
#include "step_book.h"

namespace user_data {
    [[nodiscard]] fight_plan dual_blades_plan(const step_book& known, int colour, double frames_of_wear);
} // user_data

#endif //MHFU_APP_DUAL_BLADES_PLAN_H
