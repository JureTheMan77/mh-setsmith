//
// A stop of the way of a monster. One area may be several stops, where it goes next can depend on where it came from.
//

#ifndef MHFU_APP_ROUTE_STOP_H
#define MHFU_APP_ROUTE_STOP_H

#include <utility>
#include <vector>

#include "route_turn.h"

namespace user_data {
    class route_stop {
    private:
        //// these fields cannot be changed
        int area;
        std::vector<route_turn> turns;
        ////

    public:
        route_stop(const int area, std::vector<route_turn> turns) : area(area), turns(std::move(turns)) {
        }

        [[nodiscard]] int get_area() const {
            return area;
        }

        // the most likely first, each into another area, nothing where the monster stays
        [[nodiscard]] const std::vector<route_turn>& get_turns() const {
            return turns;
        }
    };
} // user_data

#endif //MHFU_APP_ROUTE_STOP_H
