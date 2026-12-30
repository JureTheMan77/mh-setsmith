//
// What the game leaves to chance on the way of a shot. It all comes from the number the shot gets when it is fired.
//

#ifndef MHFU_APP_SHOT_CHANCE_H
#define MHFU_APP_SHOT_CHANCE_H

#include "shot_rules.h"

namespace user_data {
    class shot_chance {
    private:
        //// these fields cannot be changed
        unsigned seed;
        ////

        static constexpr int number_bits = 16;
        static constexpr unsigned whole = 0xFFFF;
        static constexpr double scale = 64000; // so the highest number is a little over 1

        // 0x09B6D888: a new number in every frame
        [[nodiscard]] constexpr unsigned mixed(const int frame, const unsigned times, const int shift) const {
            return (seed + static_cast<unsigned>(frame) * times) >> shift & whole;
        }

        // 0x09B6D8B0 and 0x09B6D8F8: only its lowest bits count
        [[nodiscard]] static constexpr unsigned lowest(const unsigned number, const int bits) {
            return number << (number_bits - bits) & whole;
        }

    public:
        static constexpr double usual = whole / scale / 2; // of the chances from 0 on

        // from 0 to 65535
        constexpr explicit shot_chance(const int seed) : seed(static_cast<unsigned>(seed)) {
        }

        // for the whole way
        [[nodiscard]] constexpr double get_fall() const {
            return lowest(seed >> 1, 15) / scale;
        }

        [[nodiscard]] constexpr double get_lift(const int frame) const {
            return lowest(mixed(frame, shot_rules::lift_step, 2), 14) / scale;
        }

        // 0 in most of the frames
        [[nodiscard]] constexpr double get_sway(const int frame) const {
            if (frame >= shot_rules::sway_until || mixed(frame, shot_rules::sway_step, 1) >= shot_rules::sway_below) {
                return 0;
            }
            constexpr double middle = 0x8000;
            return (lowest(mixed(frame, shot_rules::side_step, 4), 6) - middle) / scale;
        }
    };
} // user_data

#endif //MHFU_APP_SHOT_CHANCE_H
