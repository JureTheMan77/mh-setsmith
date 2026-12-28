//
// How a monster moves in a fight, as the import saw it.
//

#ifndef MHFU_APP_BODY_MOTION_H
#define MHFU_APP_BODY_MOTION_H

#include <utility>
#include <vector>

#include "body_stance.h"
#include "part_break.h"

namespace user_data {
    class body_motion {
    private:
        //// these fields cannot be changed
        std::vector<body_stance> stances;
        std::vector<part_break> breaks;
        ////

    public:
        // stands still, every part in reach
        body_motion() = default;

        body_motion(std::vector<body_stance> stances, std::vector<part_break> breaks) : stances(std::move(stances)), breaks(std::move(breaks)) {
        }

        // while no part has run out
        [[nodiscard]] const std::vector<body_stance>& get_stances() const {
            return stances;
        }

        // only of the parts that make it react
        [[nodiscard]] const std::vector<part_break>& get_breaks() const {
            return breaks;
        }

        [[nodiscard]] bool empty() const {
            return stances.empty();
        }
    };
} // user_data

#endif //MHFU_APP_BODY_MOTION_H
