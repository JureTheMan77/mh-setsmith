//
// A place the Veggie Elder of a zone may stand in.
//

#ifndef MHFU_APP_VEGGIE_SPOT_H
#define MHFU_APP_VEGGIE_SPOT_H

#include "picture_spot.h"

namespace user_data {
    class veggie_spot {
    private:
        //// these fields cannot be changed
        int area;
        picture_spot spot;
        ////

    public:
        veggie_spot(const int area, const picture_spot& spot) : area(area), spot(spot) {
        }

        [[nodiscard]] int get_area() const {
            return area;
        }

        [[nodiscard]] const picture_spot& get_spot() const {
            return spot;
        }
    };
} // user_data

#endif //MHFU_APP_VEGGIE_SPOT_H
