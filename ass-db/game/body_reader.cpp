#include "body_reader.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace {
    double apart(const game::point& one, const game::point& other) {
        return std::hypot(one.at(0) - other.at(0), one.at(1) - other.at(1), one.at(2) - other.at(2));
    }

    double apart(const std::vector<game::body_sphere>& one, const std::vector<game::body_sphere>& other) {
        double out = 0;
        for (std::size_t number = 0; number < one.size(); number++) {
            out += apart(one.at(number).from, other.at(number).from) + apart(one.at(number).to, other.at(number).to);
        }
        return out;
    }
}

std::vector<game::body_sphere> game::most_usual(const std::vector<std::vector<body_sphere>>& seen) {
    if (seen.empty()) {
        throw std::runtime_error("Nobody has seen the body of the monster");
    }
    return *std::ranges::min_element(seen, {}, [&](const std::vector<body_sphere>& one) {
        return std::ranges::fold_left(seen, 0.0, [&](const double sum, const std::vector<body_sphere>& other) { return sum + apart(one, other); });
    });
}
