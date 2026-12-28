//
// A gunlance: shells between the thrusts when they do more, and every Wyvern's Fire.
//

#ifndef MHFU_APP_GUNLANCE_PLAN_H
#define MHFU_APP_GUNLANCE_PLAN_H

#include "fight_plan.h"
#include "step_book.h"

namespace user_data {
    [[nodiscard]] fight_plan gunlance_plan(const step_book& known, int colour, double frames_of_wear);
} // user_data

#endif //MHFU_APP_GUNLANCE_PLAN_H
