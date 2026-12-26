//
// What changes the moves of a blade for a time.
//

#ifndef MHFU_APP_STANCE_H
#define MHFU_APP_STANCE_H

namespace user_data {
    enum class stance {
        plain,
        rested,  // dual blades out of the demon mode, the stamina comes back
        demon,   // dual blades in the demon mode, the stamina runs out
        filling, // a long sword before the gauge is full for the first time
        spirited // a long sword with the attack a full gauge gives
    };
} // user_data

#endif //MHFU_APP_STANCE_H
