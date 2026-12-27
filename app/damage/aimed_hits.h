//
// How often one arrow or bullet of a shot hits a part from one range.
//

#ifndef MHFU_APP_AIMED_HITS_H
#define MHFU_APP_AIMED_HITS_H

#include <cstddef>

namespace user_data {
    class aimed_hits {
    private:
        //// these fields cannot be changed
        std::size_t arrow;
        std::size_t part;
        double power;
        double count;
        ////

    public:
        aimed_hits(const std::size_t arrow, const std::size_t part, const double power, const double count) : arrow(arrow), part(part), power(power), count(count) {
        }

        // its place in the shot
        [[nodiscard]] std::size_t get_arrow() const {
            return arrow;
        }

        [[nodiscard]] std::size_t get_part() const {
            return part;
        }

        // the damage times this for the distance
        [[nodiscard]] double get_power() const {
            return power;
        }

        // the average of a shot, not a whole number
        [[nodiscard]] double get_count() const {
            return count;
        }
    };
} // user_data

#endif //MHFU_APP_AIMED_HITS_H
