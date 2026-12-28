#include "exact_math.h"

#include <cmath>
#include <limits>
#include <numbers>

namespace {
    constexpr double quarter = std::numbers::pi / 2;

    // the series of both for up to half a quarter turn
    double near_sine(const double angle) {
        const double square = angle * angle;
        double term = angle;
        double sum = angle;
        for (int power = 3; power <= 19; power += 2) {
            term = -term * square / (power * (power - 1));
            sum += term;
        }
        return sum;
    }

    double near_cosine(const double angle) {
        const double square = angle * angle;
        double term = 1;
        double sum = 1;
        for (int power = 2; power <= 18; power += 2) {
            term = -term * square / (power * (power - 1));
            sum += term;
        }
        return sum;
    }

    // for values up to a half
    double near_arcsine(const double value) {
        const double square = value * value;
        double power = value;
        double sum = value;
        for (int number = 1; number <= 24; number++) {
            power = power * square * (2 * number - 1) / (2 * number);
            sum += power / (2 * number + 1);
        }
        return sum;
    }
}

double allegrex::sine(const double quarter_turns) {
    if (!std::isfinite(quarter_turns)) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    const double whole = std::floor(quarter_turns + 0.5);
    const double angle = (quarter_turns - whole) * quarter;
    switch (static_cast<int>(whole - 4 * std::floor(whole / 4))) {
        case 0: return near_sine(angle);
        case 1: return near_cosine(angle);
        case 2: return -near_sine(angle);
        default: return -near_cosine(angle);
    }
}

double allegrex::cosine(const double quarter_turns) {
    return sine(quarter_turns + 1);
}

double allegrex::arcsine(const double value) {
    if (!(value >= -1 && value <= 1)) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    const double size = std::abs(value);
    const double angle = size <= 0.5 ? near_arcsine(size) : quarter - 2 * near_arcsine(std::sqrt((1 - size) / 2));
    return (value < 0 ? -angle : angle) / quarter;
}
