//
// A place or a way in the space of the game, y goes up.
//

#ifndef MHFU_APP_POINT_H
#define MHFU_APP_POINT_H

#include <array>
#include <cmath>
#include <numbers>

namespace user_data {
    using point = std::array<double, 3>;

    [[nodiscard]] constexpr double dot(const point& one, const point& other) {
        return one[0] * other[0] + one[1] * other[1] + one[2] * other[2];
    }

    // from the first point so many times along the way
    [[nodiscard]] constexpr point moved(const point& from, const point& way, const double times) {
        return {from[0] + way[0] * times, from[1] + way[1] * times, from[2] + way[2] * times};
    }

    [[nodiscard]] constexpr point between(const point& from, const point& to) {
        return moved(to, from, -1);
    }

    // of length 1, the way itself when it has no length
    [[nodiscard]] inline point direction_of(const point& way) {
        const double length = std::sqrt(dot(way, way));
        return length > 0 ? moved({}, way, 1 / length) : way;
    }

    [[nodiscard]] inline point turned_aside(const point& way, const double degrees) {
        const double angle = degrees * std::numbers::pi / 180;
        return {way[0] * std::cos(angle) + way[2] * std::sin(angle), way[1], way[2] * std::cos(angle) - way[0] * std::sin(angle)};
    }
} // user_data

#endif //MHFU_APP_POINT_H
