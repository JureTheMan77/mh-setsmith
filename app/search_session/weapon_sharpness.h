//
// The sharpness of a blade weapon as the game stores it.
//

#ifndef MHFU_APP_WEAPON_SHARPNESS_H
#define MHFU_APP_WEAPON_SHARPNESS_H

#include <array>

namespace user_data {
    class weapon_sharpness {
    private:
        //// these fields cannot be changed
        int level;                 // 0 to highest_level
        std::array<int, 7> bounds; // where red, orange, yellow, green, blue, white and purple end
        ////

    public:
        static constexpr int highest_level = 6;
        static constexpr int level_length = 50;

        weapon_sharpness(const int level, const std::array<int, 7>& bounds) : level(level), bounds(bounds) {
        }

        [[nodiscard]] int get_level() const {
            return level;
        }

        [[nodiscard]] const std::array<int, 7>& get_bounds() const {
            return bounds;
        }

        // the game cuts the bar here
        [[nodiscard]] static constexpr int length_at(const int level) {
            return 150 + level_length * level;
        }
    };
} // user_data

#endif //MHFU_APP_WEAPON_SHARPNESS_H
