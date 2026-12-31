//
// The health of a monster in the quests of one rank.
//

#ifndef MHFU_APP_HEALTH_RANGE_H
#define MHFU_APP_HEALTH_RANGE_H

#include "guide_rank.h"

namespace user_data {
    class health_range {
    private:
        //// these fields cannot be changed
        guide_rank rank;
        int least;
        int most;
        ////

    public:
        health_range(const guide_rank rank, const int least, const int most)
            : rank(rank), least(least), most(most) {
        }

        [[nodiscard]] guide_rank get_rank() const {
            return rank;
        }

        [[nodiscard]] int get_least() const {
            return least;
        }

        [[nodiscard]] int get_most() const {
            return most;
        }

        [[nodiscard]] bool operator==(const health_range&) const = default;
    };
} // user_data

#endif //MHFU_APP_HEALTH_RANGE_H
