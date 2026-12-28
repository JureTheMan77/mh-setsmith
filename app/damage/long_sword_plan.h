//
// A long sword: the spirit gauge is filled once, then kept full enough for the attack it gives.
//

#ifndef MHFU_APP_LONG_SWORD_PLAN_H
#define MHFU_APP_LONG_SWORD_PLAN_H

#include "fight_plan.h"
#include "step_book.h"

namespace user_data {
    [[nodiscard]] fight_plan long_sword_plan(const step_book& known, int colour, double frames_of_wear);
} // user_data

#endif //MHFU_APP_LONG_SWORD_PLAN_H
