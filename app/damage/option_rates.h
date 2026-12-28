//
// What an option of a target_choice does in a frame, before the rank takes its part.
//

#ifndef MHFU_APP_OPTION_RATES_H
#define MHFU_APP_OPTION_RATES_H

#include <array>

#include "dose_rate.h"
#include "status_kind.h"

namespace user_data {
    struct option_rates {
        double raw = 0; // counts more on a paralysed monster
        double other = 0; // element and the like, no poison
        double to_part = 0; // against the health of the part
        std::array<dose_rate, status_count> doses{};
        dose_rate poison{};

        [[nodiscard]] double get_damage() const {
            return raw + other;
        }
    };

    // the one to wake a sleeping monster with
    struct strong_hit {
        double raw = 0;
        double other = 0;
        double frames = 0;
    };

    // how much more raw damage counts on a monster that does not move, values of the game
    struct status_rules {
        double raised; // paralysed
        double asleep;
        double sleep_wait; // frames until a hit counts so much
    };
} // user_data

#endif //MHFU_APP_OPTION_RATES_H
