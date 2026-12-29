#include "monster_attacks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace {
    // the game sees a hunter as two balls
    constexpr double body_radius = 40;
    constexpr std::array body_heights = {50.0, 90.0};

    double distance_to(const game::attack_shape& shape, const game::point& from) {
        double length = 0;
        double along = 0;
        for (std::size_t axis = 0; axis < from.size(); axis++) {
            const double stretch = shape.to.at(axis) - shape.from.at(axis);
            length += stretch * stretch;
            along += stretch * (from.at(axis) - shape.from.at(axis));
        }
        const double share = length > 0 ? std::clamp(along / length, 0.0, 1.0) : 0;
        double out = 0;
        for (std::size_t axis = 0; axis < from.size(); axis++) {
            const double apart = std::lerp(shape.from.at(axis), shape.to.at(axis), share) - from.at(axis);
            out += apart * apart;
        }
        return std::sqrt(out);
    }
}

bool game::touches(const monster_attack& attack, const double x, const double z, const double ground) {
    return std::ranges::any_of(attack.shapes, [&](const attack_shape& shape) {
        return std::ranges::any_of(body_heights, [&](const double height) { return distance_to(shape, {x, ground + height, z}) <= shape.radius + body_radius; });
    });
}
