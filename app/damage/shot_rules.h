//
// What the code of the game does with every shot. A test holds these against its CODE_VALUE.
//

#ifndef MHFU_APP_SHOT_RULES_H
#define MHFU_APP_SHOT_RULES_H

namespace user_data::shot_rules {
    inline constexpr int swell_every = 4; // frames, of Pellet S
    inline constexpr double thrown_back = 1.2; // of the speed towards the sphere, the game doubles 0.6
    inline constexpr int quiet_after_bounce = 4; // frames in which it hits nothing
} // user_data::shot_rules

#endif //MHFU_APP_SHOT_RULES_H
