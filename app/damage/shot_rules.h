//
// What the code of the game does with every shot. A test holds these against its CODE_VALUE.
//

#ifndef MHFU_APP_SHOT_RULES_H
#define MHFU_APP_SHOT_RULES_H

namespace user_data::shot_rules {
    inline constexpr int swell_every = 4; // frames, of Pellet S
    inline constexpr double thrown_back = 1.2; // of the speed towards the sphere, the game doubles 0.6
    inline constexpr int quiet_after_bounce = 4; // frames in which it hits nothing
    inline constexpr int quiet_after_hit = 2; // the same of a shot that goes through, 0x09B69F00
    inline constexpr int turned_from = 5; // the first frame after which a bullet points along its way, measured
    inline constexpr int sway_until = 20; // the first frame without a push to the side
    inline constexpr unsigned sway_below = 0x2000; // of 65536, how often a frame has one
    inline constexpr unsigned lift_step = 0x147F; // what a frame adds to the number of the shot
    inline constexpr unsigned sway_step = 0x3045;
    inline constexpr unsigned side_step = 0x3121;
} // user_data::shot_rules

#endif //MHFU_APP_SHOT_RULES_H
