//
// A place on the picture of a zone, in its pixels.
//

#ifndef MHFU_APP_PICTURE_SPOT_H
#define MHFU_APP_PICTURE_SPOT_H

namespace user_data {
    class picture_spot {
    private:
        //// these fields cannot be changed
        double x;
        double y;
        ////

    public:
        picture_spot(const double x, const double y) : x(x), y(y) {
        }

        [[nodiscard]] double get_x() const {
            return x;
        }

        [[nodiscard]] double get_y() const {
            return y;
        }

        [[nodiscard]] bool operator==(const picture_spot&) const = default;
    };
} // user_data

#endif //MHFU_APP_PICTURE_SPOT_H
