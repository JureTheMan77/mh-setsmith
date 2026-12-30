//
// How an arrow or a bullet flies. Times are frames of the game.
//

#ifndef MHFU_APP_FLIGHT_H
#define MHFU_APP_FLIGHT_H

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include "flight_drift.h"
#include "flight_kind.h"
#include "shot_range.h"

namespace user_data {
    class flight {
    private:
        //// these fields cannot be changed
        flight_kind kind;
        int most_hits;
        double speed;
        double slowed;
        double angle;
        std::vector<shot_range> ranges;
        std::vector<double> radii;
        double speed_spread;
        flight_drift drift;
        ////

    public:
        // at least one range and one radius, more radii when it swells; chance adds up to the whole spread to the speed
        flight(const flight_kind kind, const int most_hits, const double speed, const double slowed, const double angle, std::vector<shot_range> ranges, std::vector<double> radii, const double speed_spread = 0,
               const flight_drift& drift = flight_drift())
            : kind(kind), most_hits(most_hits), speed(speed), slowed(slowed), angle(angle), ranges(std::move(ranges)), radii(std::move(radii)), speed_spread(speed_spread), drift(drift) {
        }

        [[nodiscard]] flight_kind get_kind() const {
            return kind;
        }

        [[nodiscard]] int get_most_hits() const {
            return most_hits;
        }

        // in a frame, by a chance from 0 to 1
        [[nodiscard]] double get_speed(const double chance = 0.5) const {
            return speed + speed_spread * chance;
        }

        // the speed after a hit times this
        [[nodiscard]] double get_slowed() const {
            return slowed;
        }

        // degrees to the side
        [[nodiscard]] double get_angle() const {
            return angle;
        }

        // from the nearest on, after the last one the shot is gone
        [[nodiscard]] const std::vector<shot_range>& get_ranges() const {
            return ranges;
        }

        [[nodiscard]] const std::vector<double>& get_radii() const {
            return radii;
        }

        // what pulls it off the straight way
        [[nodiscard]] const flight_drift& get_drift() const {
            return drift;
        }

        [[nodiscard]] bool operator==(const flight&) const = default;

        // the range with the most power, the nearest of them
        [[nodiscard]] std::size_t best_range() const {
            return static_cast<std::size_t>(std::ranges::max_element(ranges, {}, &shot_range::get_power) - ranges.begin());
        }

        // the nearest range as strong as the next one
        [[nodiscard]] flight strong_from_near() const {
            flight out = *this;
            if (ranges.size() > 1) {
                out.ranges.front() = shot_range(ranges.front().get_last_frame(), ranges.at(1).get_power());
            }
            return out;
        }

        // the speed times and plus something and the ranges times something, the spread of the speed too
        [[nodiscard]] flight changed(const double speed_times, const double speed_more, const double reach, const double spread_times) const {
            std::vector<shot_range> longer;
            for (const shot_range& one : ranges) {
                longer.emplace_back(one.get_last_frame() * reach, one.get_power());
            }
            return {kind, most_hits, speed * speed_times + speed_more, slowed, angle, std::move(longer), radii, speed_spread * spread_times, drift};
        }

        [[nodiscard]] flight drifting(const flight_drift& other) const {
            flight out = *this;
            out.drift = other;
            return out;
        }
    };
} // user_data

#endif //MHFU_APP_FLIGHT_H
