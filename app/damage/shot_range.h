//
// The power of a shot up to some frame of its flight.
//

#ifndef MHFU_APP_SHOT_RANGE_H
#define MHFU_APP_SHOT_RANGE_H

namespace user_data {
    class shot_range {
    private:
        //// these fields cannot be changed
        double last_frame;
        double power;
        ////

    public:
        shot_range(const double last_frame, const double power) : last_frame(last_frame), power(power) {
        }

        [[nodiscard]] double get_last_frame() const {
            return last_frame;
        }

        // the damage times this, 1.5 from the critical distance
        [[nodiscard]] double get_power() const {
            return power;
        }

        [[nodiscard]] bool operator==(const shot_range&) const = default;
    };
} // user_data

#endif //MHFU_APP_SHOT_RANGE_H
