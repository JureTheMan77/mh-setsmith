//
// How the bombs of Clust S fly off from where the shot hits.
//

#ifndef MHFU_APP_BOMB_FLIGHT_H
#define MHFU_APP_BOMB_FLIGHT_H

namespace user_data {
    // Each bomb has a chance from 0 to 1 of its own, a spread is what it changes.
    class bomb_flight {
    private:
        //// these fields cannot be changed
        double speed;
        double speed_spread;
        double up;
        double fall;
        double fall_spread;
        int waits;
        double radius;
        ////

    public:
        bomb_flight(const double speed, const double speed_spread, const double up, const double fall, const double fall_spread, const int waits, const double radius)
            : speed(speed), speed_spread(speed_spread), up(up), fall(fall), fall_spread(fall_spread), waits(waits), radius(radius) {
        }

        // along both sides in a frame
        [[nodiscard]] double get_speed(const double chance) const {
            return speed + speed_spread * chance;
        }

        // at the start
        [[nodiscard]] double get_rise(const double chance) const {
            return up * get_speed(chance);
        }

        // what a frame takes of the rise
        [[nodiscard]] double get_fall(const double chance) const {
            return fall + fall_spread * chance;
        }

        // the frames in which it touches nothing
        [[nodiscard]] int get_waits() const {
            return waits;
        }

        [[nodiscard]] double get_radius() const {
            return radius;
        }

        [[nodiscard]] bool operator==(const bomb_flight&) const = default;
    };
} // user_data

#endif //MHFU_APP_BOMB_FLIGHT_H
