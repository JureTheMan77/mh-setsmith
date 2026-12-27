#include "aim_ways.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace user_data {
    std::vector<way> ways_to(const std::vector<body_sphere>& body, const int around, const std::vector<double>& heights) {
        constexpr double shoulder = 120;
        constexpr double beside = 600; // from the sphere, only for the slope
        double ground = body.front().get_from()[1];
        for (const body_sphere& one : body) {
            ground = std::min(ground, std::min(one.get_from()[1], one.get_to()[1]) - one.get_radius());
        }
        std::vector<way> out;
        for (const body_sphere& one : body) {
            std::vector<point> places = {one.get_from()};
            if (one.get_to() != one.get_from()) {
                places.push_back(one.get_to());
                places.push_back(moved(one.get_from(), between(one.get_from(), one.get_to()), 0.5));
            }
            for (const point& at : places) {
                for (const double height : heights) {
                    for (int side = 0; side < around; side++) {
                        const double angle = 2 * std::numbers::pi * side / around;
                        const double distance = beside + one.get_radius();
                        const point hunter = {at[0] + distance * std::cos(angle), ground + shoulder, at[2] + distance * std::sin(angle)};
                        const point place = {at[0], at[1] + height * one.get_radius(), at[2]};
                        out.push_back({place, direction_of(between(hunter, place))});
                    }
                }
            }
        }
        return out;
    }
} // user_data
