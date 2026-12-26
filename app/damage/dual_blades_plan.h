//
// Dual blades: the demon mode until the stamina is gone, then attacks without it until the stamina is back.
//

#ifndef MHFU_APP_DUAL_BLADES_PLAN_H
#define MHFU_APP_DUAL_BLADES_PLAN_H

#include "attacker.h"
#include "fight_plan.h"
#include "move_book.h"
#include "target_part.h"

namespace user_data {
    [[nodiscard]] fight_plan dual_blades_plan(const attacker& weapon, const target_part& part, int colour, const move_book& book, double frames_of_wear);
} // user_data

#endif //MHFU_APP_DUAL_BLADES_PLAN_H
