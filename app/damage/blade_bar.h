//
// The bar of the blade, 0 red to 6 purple.
//

#ifndef MHFU_APP_BLADE_BAR_H
#define MHFU_APP_BLADE_BAR_H

#include <algorithm>
#include <array>
#include <cstddef>

#include "search_session/weapon_sharpness.h"

namespace user_data {
    class blade_bar {
    private:
        std::array<int, 7> bounds;
        int length;

    public:
        static constexpr int red = 0;

        explicit blade_bar(const weapon_sharpness& sharpness) : bounds(sharpness.get_bounds()), length(weapon_sharpness::length_at(sharpness.get_level())) {
        }

        [[nodiscard]] int top_colour() const {
            const auto found = std::ranges::find_if(bounds, [&](const int bound) { return bound >= length; });
            return found != bounds.end() ? static_cast<int>(found - bounds.begin()) : static_cast<int>(bounds.size()) - 1;
        }

        [[nodiscard]] int get_length() const {
            return length;
        }

        // the colour of the blade when so much of the bar is left
        [[nodiscard]] int colour_at(const double left) const {
            int out = top_colour();
            while (out > red && left <= end_of(out)) {
                out = next_below(out);
            }
            return out;
        }

        // how much of the bar is left when the colour is used up
        [[nodiscard]] int end_of(const int colour) const {
            return colour > red ? std::min(bounds.at(static_cast<std::size_t>(colour) - 1), length) : 0;
        }

        [[nodiscard]] int length_of(const int colour) const {
            return std::min(bounds.at(static_cast<std::size_t>(colour)), length) - end_of(colour);
        }

        // some blades skip a colour
        [[nodiscard]] int next_below(const int colour) const {
            int out = colour - 1;
            while (out > red && length_of(out) <= 0) {
                out--;
            }
            return std::max(out, red);
        }
    };
} // user_data

#endif //MHFU_APP_BLADE_BAR_H
