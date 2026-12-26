//
// A long sword: the spirit gauge is filled once, then kept full enough for the attack it gives.
//

#ifndef MHFU_APP_LONG_SWORD_PLAN_H
#define MHFU_APP_LONG_SWORD_PLAN_H

#include "attacker.h"
#include "fight_plan.h"
#include "move_book.h"
#include "target_part.h"

namespace user_data {
    [[nodiscard]] fight_plan long_sword_plan(const attacker& weapon, const target_part& part, int colour, const move_book& book, double frames_of_wear);
} // user_data

#endif //MHFU_APP_LONG_SWORD_PLAN_H
