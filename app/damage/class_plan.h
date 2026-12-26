//
// The best a blade can do with one colour, with the gauge, the stamina or the shells of its class.
//

#ifndef MHFU_APP_CLASS_PLAN_H
#define MHFU_APP_CLASS_PLAN_H

#include "attacker.h"
#include "fight_plan.h"
#include "move_book.h"
#include "target_part.h"

namespace user_data {
    inline constexpr double fight_frames = 5 * 60 * 30;

    // the colour is 0 red to 6 purple, every unit of wear costs so many frames of sharpening
    [[nodiscard]] fight_plan class_plan(const attacker& weapon, const target_part& part, int colour, const move_book& book, double frames_of_wear = 0);
} // user_data

#endif //MHFU_APP_CLASS_PLAN_H
