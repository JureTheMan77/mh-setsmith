//
// What a reward of a quest waits for.
//

#ifndef MHFU_APP_REWARD_KIND_H
#define MHFU_APP_REWARD_KIND_H

namespace user_data {
    // main and extra come always, slain when the target was killed, the rest for at least or within so many
    enum class reward_kind { main, extra, slain, hunted, minutes, points };
} // user_data

#endif //MHFU_APP_REWARD_KIND_H
