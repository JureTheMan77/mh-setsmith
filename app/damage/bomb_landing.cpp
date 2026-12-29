#include "bomb_landing.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace user_data {
    namespace {
        // a sphere of the body made larger, ready to be asked often
        struct near_sphere {
            const body_sphere* sphere;
            point axis;
            double per_square; // 0 when it does not stretch
            double touched; // the squares of how far from the axis
            double blown;
        };

        near_sphere near_of(const body_sphere& sphere, const double radius, const double blast_radius) {
            const point axis = between(sphere.get_from(), sphere.get_to());
            const double square = dot(axis, axis);
            const auto reach = [&](const double more) { return (sphere.get_radius() + more) * (sphere.get_radius() + more); };
            return {&sphere, axis, square > 0 ? 1 / square : 0, reach(radius), reach(blast_radius)};
        }

        // the game takes the first sphere in its list
        const body_sphere* reached_from(const std::vector<near_sphere>& body, const point& at, double near_sphere::* const reach) {
            for (const near_sphere& one : body) {
                const point to = between(one.sphere->get_from(), at);
                const point away = moved(to, one.axis, -std::clamp(dot(to, one.axis) * one.per_square, 0.0, 1.0));
                if (dot(away, away) <= one.*reach) {
                    return one.sphere;
                }
            }
            return nullptr;
        }
    }

    bomb_share land_bombs(const bomb_flight& bomb, const double blast_radius, const std::vector<body_sphere>& body, const point& from, const double chance) {
        constexpr int longest = 120; // frames, all of them are down long before
        constexpr int over_ground = 10; // before that it does not look for the ground, 0x09B6D0CC
        constexpr std::array sides = {point{1, 0, 1}, point{1, 0, -1}, point{-1, 0, 1}, point{-1, 0, -1}};
        constexpr double share = 1.0 / sides.size();
        // all four rise and fall alike, by frame how far to the side and how high
        std::vector<std::array<double, 2>> places;
        double rise = bomb.get_rise(chance);
        double height = from[1];
        double farthest = 0;
        bool lands = false;
        for (int frame = 1; frame <= longest && !lands; frame++) {
            rise -= bomb.get_fall(chance);
            height += rise;
            const double aside = bomb.get_speed(chance) * frame;
            places.push_back({aside, height});
            farthest = std::max(farthest, std::hypot(aside, aside, height - from[1]));
            lands = frame >= over_ground && height <= 0;
        }
        std::vector<near_sphere> near;
        for (const body_sphere& sphere : body) {
            if (sphere.is_within(from, farthest + std::max(bomb.get_radius(), blast_radius))) {
                near.push_back(near_of(sphere, bomb.get_radius(), blast_radius));
            }
        }
        bomb_share out;
        for (const point& side : sides) {
            const auto place = [&](const std::array<double, 2>& one) { return point{from[0] + side[0] * one[0], one[1], from[2] + side[2] * one[0]}; };
            const body_sphere* touched = nullptr;
            auto next = static_cast<std::size_t>(bomb.get_waits());
            while (next < places.size() && touched == nullptr) {
                touched = reached_from(near, place(places[next++]), &near_sphere::touched);
            }
            if (touched != nullptr) {
                out.touched[static_cast<std::size_t>(touched->get_part())] += share;
            }
            // one that touches the monster in its last frame does both
            if (lands && (touched == nullptr || next == places.size()) && reached_from(near, place(places.back()), &near_sphere::blown) != nullptr) {
                out.from_ground += share;
            }
        }
        return out;
    }
} // user_data
