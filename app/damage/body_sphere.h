//
// One of the spheres a monster is hit in. It can stretch from one point to another.
//

#ifndef MHFU_APP_BODY_SPHERE_H
#define MHFU_APP_BODY_SPHERE_H

#include <algorithm>

#include "point.h"

namespace user_data {
    class body_sphere {
    private:
        //// these fields cannot be changed
        int part;
        double radius;
        point from;
        point to;
        ////

    public:
        body_sphere(const int part, const double radius, const point& from, const point& to) : part(part), radius(radius), from(from), to(to) {
        }

        // the place of the part among those of the monster
        [[nodiscard]] int get_part() const {
            return part;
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
    };
} // user_data

#endif //MHFU_APP_BODY_SPHERE_H
