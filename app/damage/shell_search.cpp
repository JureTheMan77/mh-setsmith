#include "shell_search.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

#include "aim_ways.h"
#include "point.h"

namespace user_data {
    namespace {
        double place_on(const double value) {
            return std::clamp(value, 0.0, 1.0);
        }

        // the square of the way between two straight lines with ends
        double apart(const point& one, const point& one_way, const point& other, const point& other_way) {
            constexpr double parallel = 1e-9;
            const point off = between(other, one);
            const double one_square = dot(one_way, one_way);
            const double other_square = dot(other_way, other_way);
            const double one_off = dot(one_way, off);
            const double other_off = dot(other_way, off);
            double one_at = 0;
            double other_at = 0;
            if (one_square > 0 && other_square > 0) {
                const double both = dot(one_way, other_way);
                const double turn = one_square * other_square - both * both;
                one_at = turn > parallel * one_square * other_square ? place_on((both * other_off - one_off * other_square) / turn) : 0;
                other_at = place_on((both * one_at + other_off) / other_square);
                one_at = place_on((both * other_at - one_off) / one_square);
            }
            else if (one_square > 0) {
                one_at = place_on(-one_off / one_square);
            }
            else if (other_square > 0) {
                other_at = place_on(other_off / other_square);
            }
            const point rest = between(moved(other, other_way, other_at), moved(one, one_way, one_at));
            return dot(rest, rest);
        }

        bool touches(const point& hand, const point& direction, const shell_shape& shape, const body_sphere& sphere) {
            const double most = shape.get_radius() + sphere.get_radius();
            return apart(moved(hand, direction, shape.get_from()), moved({}, direction, shape.get_to() - shape.get_from()), sphere.get_from(), between(sphere.get_from(), sphere.get_to())) <= most * most;
        }

        // the game takes the first in its list, not the nearest
        std::optional<std::size_t> hit_first(const point& hand, const point& direction, const shell_shape& shape, const std::vector<body_sphere>& body) {
            const auto found = std::ranges::find_if(body, [&](const body_sphere& sphere) { return touches(hand, direction, shape, sphere); });
            return found != body.end() ? std::optional(static_cast<std::size_t>(found->get_part())) : std::nullopt;
        }
    }

    std::vector<std::set<std::size_t>> parts_of_shells(const std::vector<body_sphere>& body, const std::size_t parts, const shell_shape& thrust, const std::vector<shell_shape>& shell) {
        constexpr int sides = 16;
        constexpr std::array depths = {0.1, 0.5, 0.9}; // of the radius, from the middle of the sphere to the end of the lance
        const shell_shape hunter(0, 0, 0);
        std::vector<std::set<std::size_t>> out(parts);
        for (const way& line : ways_to(body, sides, {0, 0.6})) {
            for (const body_sphere& sphere : body) {
                if (!touches(line.from, line.direction, hunter, sphere)) {
                    continue;
                }
                for (const double depth : depths) {
                    // the end of the lance lies between the skin and the middle
                    const point hand = moved(line.from, line.direction, -(thrust.get_to() + depth * sphere.get_radius()));
                    const std::optional<std::size_t> stabbed = hit_first(hand, line.direction, thrust, body);
                    if (!stabbed || hit_first(hand, line.direction, hunter, body)) {
                        continue;
                    }
                    for (const shell_shape& shape : shell) {
                        if (const std::optional<std::size_t> shot = hit_first(hand, line.direction, shape, body)) {
                            out.at(*stabbed).insert(*shot);
                            break;
                        }
                    }
                }
            }
        }
        return out;
    }
} // user_data
