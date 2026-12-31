//
// A place on the picture of a map.
//

#ifndef MHFU_ASS_DB_PICTURE_SPOT_H
#define MHFU_ASS_DB_PICTURE_SPOT_H

#include <compare>

namespace game {
    struct picture_spot {
        double x;
        double y;

        auto operator<=>(const picture_spot&) const = default;
    };
}

#endif //MHFU_ASS_DB_PICTURE_SPOT_H
