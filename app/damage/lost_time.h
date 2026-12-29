//
// The part of the time a hunter spends on the attacks of a monster, by the part of the monster it stands beside.
//

#ifndef MHFU_APP_LOST_TIME_H
#define MHFU_APP_LOST_TIME_H

#include <cstddef>
#include <utility>
#include <vector>

#include "fight_phase.h"

namespace user_data {
    class lost_time {
    private:
        //// these fields cannot be changed
        std::vector<double> calm;
        std::vector<double> rage;
        ////

    public:
        // no attacks
        lost_time() = default;

        // by part
        lost_time(std::vector<double> calm, std::vector<double> rage) : calm(std::move(calm)), rage(std::move(rage)) {
        }

        // a monster that lies attacks nobody
        [[nodiscard]] double of(const fight_phase phase, const std::size_t part) const {
            const std::vector<double>* const lost = phase == fight_phase::calm ? &calm : phase == fight_phase::rage ? &rage : nullptr;
            return lost != nullptr && part < lost->size() ? (*lost)[part] : 0;
        }
    };
} // user_data

#endif //MHFU_APP_LOST_TIME_H
