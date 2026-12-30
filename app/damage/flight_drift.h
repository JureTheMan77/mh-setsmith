//
// What pulls a shot off its straight way. Everything is added to the speed in a frame.
//

#ifndef MHFU_APP_FLIGHT_DRIFT_H
#define MHFU_APP_FLIGHT_DRIFT_H

namespace user_data {
    class flight_drift {
    private:
        //// these fields cannot be changed
        double fall;
        double fall_spread;
        int fall_after;
        double lift;
        double sway;
        bool turning;
        ////

    public:
        flight_drift(const double fall, const double fall_spread, const int fall_after, const double lift, const double sway, const bool turning = false)
            : fall(fall), fall_spread(fall_spread), fall_after(fall_after), lift(lift), sway(sway), turning(turning) {
        }

        // of a shot that flies straight
        flight_drift() : flight_drift(0, 0, 0, 0, 0) {
        }

        // down, by a chance that is one for the whole way
        [[nodiscard]] double get_fall(const double chance) const {
            return fall + fall_spread * chance;
        }

        // the first frame it falls in
        [[nodiscard]] int get_fall_after() const {
            return fall_after;
        }

        // up: times the speed along the ground and a chance of every frame
        [[nodiscard]] double get_lift() const {
            return lift;
        }

        // to the side in some of the first frames: times a chance from -0.5 to 0.5
        [[nodiscard]] double get_sway() const {
            return sway;
        }

        // whether up and the side follow its way like those of a bullet, an arrow keeps those of the start
        [[nodiscard]] bool is_turning() const {
            return turning;
        }

        [[nodiscard]] flight_drift changed(const double fall_more, const double fall_spread_times, const double lift_more, const double sway_times) const {
            return {fall + fall_more, fall_spread * fall_spread_times, fall_after, lift + lift_more, sway * sway_times, turning};
        }

        [[nodiscard]] bool operator==(const flight_drift&) const = default;
    };
} // user_data

#endif //MHFU_APP_FLIGHT_DRIFT_H
