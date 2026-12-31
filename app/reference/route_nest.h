//
// Where a monster with little health left goes to sleep.
//

#ifndef MHFU_APP_ROUTE_NEST_H
#define MHFU_APP_ROUTE_NEST_H

#include "picture_spot.h"

namespace user_data {
    class route_nest {
    private:
        //// these fields cannot be changed
        int area;
        picture_spot spot;
        ////

    public:
        route_nest(const int area, const picture_spot& spot) : area(area), spot(spot) {
        }

        [[nodiscard]] int get_area() const {
            return area;
        }

        [[nodiscard]] const picture_spot& get_spot() const {
            return spot;
        }
    };
} // user_data

#endif //MHFU_APP_ROUTE_NEST_H
