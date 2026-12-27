//
// One of the arrows a shot of a bow is made of.
//

#ifndef MHFU_APP_ARROW_H
#define MHFU_APP_ARROW_H

#include <utility>

#include "flight.h"

namespace user_data {
    class arrow {
    private:
        //// these fields cannot be changed
        int power;
        flight way;
        ////

    public:
        arrow(const int power, flight way) : power(power), way(std::move(way)) {
        }

        // percent of the attack for each hit
        [[nodiscard]] int get_power() const {
            return power;
        }

        // at full charge
        [[nodiscard]] const flight& get_flight() const {
            return way;
        }
    };
} // user_data

#endif //MHFU_APP_ARROW_H
