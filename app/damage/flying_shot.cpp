#include "flying_shot.h"

#include <cmath>

#include "shot_rules.h"

namespace user_data {
    flying_shot::flying_shot(const point& from, const point& velocity, const flight_drift& drift, const std::optional<shot_chance> chance)
        : place(from), velocity(velocity), ahead(direction_of(velocity)), drift(drift), chance(chance), fall(drift.get_fall(chance ? chance->get_fall() : shot_chance::usual)) {
    }

    void flying_shot::fly() {
        frame++;
        // 0x09B6CD38 and 0x09B89DEC, first the speed and then the place
        const double lift = drift.get_lift() * std::hypot(velocity[0], velocity[2]) * (chance ? chance->get_lift(frame) : shot_chance::usual);
        const double sway = drift.get_sway() * (chance ? chance->get_sway(frame) : 0);
        if (const double level = std::hypot(ahead[0], ahead[2]); level > 0) {
            const point aside = {ahead[2] / level, 0, -ahead[0] / level};
            // square to where it points, so one that rises is held back
            const point up = {-ahead[0] / level * ahead[1], level, -ahead[2] / level * ahead[1]};
            velocity = moved(moved(velocity, up, lift), aside, sway);
        }
        if (frame >= drift.get_fall_after()) {
            velocity[1] -= fall;
        }
        place = moved(place, velocity, 1);
        if (drift.is_turning() && frame >= shot_rules::turned_from) {
            ahead = direction_of(velocity);
        }
    }

    void flying_shot::slow(const double times) {
        velocity = moved({}, velocity, times);
    }

    void flying_shot::bounce(const point& middle) {
        const point off = direction_of(between(middle, place));
        velocity = moved(velocity, off, -shot_rules::thrown_back * dot(velocity, off));
    }
} // user_data
