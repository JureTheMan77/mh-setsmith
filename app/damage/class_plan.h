//
// The best a blade can do with one colour, with the gauge, the stamina or the shells of its class.
//

#ifndef MHFU_APP_CLASS_PLAN_H
#define MHFU_APP_CLASS_PLAN_H

#include "fight_plan.h"
#include "step_book.h"

namespace user_data {
    inline constexpr double fight_frames = 5 * 60 * 30;

    // the colour is 0 red to 6 purple, every unit of wear costs so many frames of sharpening
    [[nodiscard]] fight_plan class_plan(const step_book& known, int colour, double frames_of_wear = 0);
} // user_data

#endif //MHFU_APP_CLASS_PLAN_H
