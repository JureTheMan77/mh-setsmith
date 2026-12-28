//
// What an option of a target_choice does in a frame, before the rank takes its part.
//

#ifndef MHFU_APP_OPTION_RATES_H
#define MHFU_APP_OPTION_RATES_H

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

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

    // Shots that only build up a status, fired when that pays and there are some left.
    struct status_load {
        std::optional<status_kind> kind; // poison without one
        std::size_t supply; // the place among the supplies
        double frames; // of one shot
        double setup; // before the first one
        std::vector<option_rates> rates; // by option
    };

    struct status_loads {
        std::vector<status_load> loads{};
        std::vector<int> supplies{}; // shots the hunter carries, several loads can share them
    };

    // how much more raw damage counts on a monster that does not move, values of the game
    struct status_rules {
        double raised; // paralysed
        double asleep;
        double sleep_wait; // frames until a hit counts so much
    };
} // user_data

#endif //MHFU_APP_OPTION_RATES_H
