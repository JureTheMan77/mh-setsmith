//
// An area of the way of a monster.
//

#ifndef MHFU_APP_ROUTE_STAY_H
#define MHFU_APP_ROUTE_STAY_H

#include "picture_spot.h"

namespace user_data {
    class route_stay {
    private:
        //// these fields cannot be changed
        int area;
        double share;
        picture_spot spot;
        ////

    public:
        route_stay(const int area, const double share, const picture_spot& spot) : area(area), share(share), spot(spot) {
        }

        [[nodiscard]] int get_area() const {
            return area;
        }

        // of its time, up to 1
        [[nodiscard]] double get_share() const {
            return share;
        }

        // the middle of where it was
        [[nodiscard]] const picture_spot& get_spot() const {
            return spot;
        }
    };
} // user_data

#endif //MHFU_APP_ROUTE_STAY_H
