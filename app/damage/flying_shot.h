//
// One arrow or bullet in the air.
//

#ifndef MHFU_APP_FLYING_SHOT_H
#define MHFU_APP_FLYING_SHOT_H

#include <optional>

#include "flight_drift.h"
#include "point.h"
#include "shot_chance.h"

namespace user_data {
    class flying_shot {
    private:
        point place;
        point velocity; // in a frame
        point ahead; // where it points
        flight_drift drift;
        std::optional<shot_chance> chance;
        double fall;
        int frame = 0;

    public:
        // without a chance it flies as shots do on average
        flying_shot(const point& from, const point& velocity, const flight_drift& drift, std::optional<shot_chance> chance = std::nullopt);

        // to its place in the next frame
        void fly();

        // the speed times this
        void slow(double times);

        // off a ball whose middle is there, like a ball itself
        void bounce(const point& middle);

        [[nodiscard]] const point& get_place() const {
            return place;
        }
    };
} // user_data

#endif //MHFU_APP_FLYING_SHOT_H
