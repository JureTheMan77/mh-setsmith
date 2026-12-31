//
// One of the spheres a monster is hit in. It can stretch from one point to another.
//

#ifndef MHFU_APP_BODY_SPHERE_H
#define MHFU_APP_BODY_SPHERE_H

#include <algorithm>
#include <optional>

#include "point.h"

namespace user_data {
    class body_sphere {
    private:
        //// these fields cannot be changed
        int part;
        double radius;
        point from;
        point to;
        int counted;
        ////

    public:
        // without the last one its damage counts against the health of the part itself
        body_sphere(const int part, const double radius, const point& from, const point& to, const std::optional<int> counted = {})
            : part(part), radius(radius), from(from), to(to), counted(counted.value_or(part)) {
        }

        // the place of the part among those of the monster
        [[nodiscard]] int get_part() const {
            return part;
        }

        // the place of the health it wears down among those of the monster
        [[nodiscard]] int get_counted() const {
            return counted;
        }

        [[nodiscard]] double get_radius() const {
            return radius;
        }

        [[nodiscard]] const point& get_from() const {
            return from;
        }

        // the same as the other end when it does not stretch
        [[nodiscard]] const point& get_to() const {
            return to;
        }

        // whether a ball around the point touches it
        [[nodiscard]] bool is_within(const point& at, const double distance) const {
            const point axis = between(from, to);
            const double square = dot(axis, axis);
            const double along = square > 0 ? std::clamp(dot(between(from, at), axis) / square, 0.0, 1.0) : 0;
            const point away = between(moved(from, axis, along), at);
            return dot(away, away) <= (radius + distance) * (radius + distance);
        }

        // whether a ball that moves from one place to the other touches it
        [[nodiscard]] bool is_met(const point& start, const point& end, const double distance) const {
            const point way = between(start, end);
            const point axis = between(from, to);
            const point apart = between(from, start);
            const double way_square = dot(way, way);
            const double square = dot(axis, axis);
            const double way_apart = dot(way, apart);
            const double axis_apart = dot(axis, apart);
            const double both = dot(way, axis);
            const auto share = [](const double part, const double whole) { return whole > 0 ? std::clamp(part / whole, 0.0, 1.0) : 0; };
            // the nearest places of two lines, then as far as both of them go
            double done = share(both * axis_apart - way_apart * square, way_square * square - both * both);
            const double along = share(both * done + axis_apart, square);
            done = share(both * along - way_apart, way_square);
            const point away = between(moved(from, axis, along), moved(start, way, done));
            return dot(away, away) <= (radius + distance) * (radius + distance);
        }
    };
} // user_data

#endif //MHFU_APP_BODY_SPHERE_H
