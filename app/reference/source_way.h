//
// How an item is obtained.
//

#ifndef MHFU_APP_SOURCE_WAY_H
#define MHFU_APP_SOURCE_WAY_H

#include "gather_way.h"

namespace user_data {
    // in the order the reference lists them
    enum class source_way { reward, supply, carve, capture, broken_part, gather, mine, bugs, shop, offer, points, trenya, farm, veggie_trade, veggie_gift, gift };

    [[nodiscard]] constexpr source_way way_of(const gather_way way) {
        switch (way) {
            case gather_way::gather: return source_way::gather;
            case gather_way::mine: return source_way::mine;
            case gather_way::bugs: break;
        }
        return source_way::bugs;
    }
} // user_data

#endif //MHFU_APP_SOURCE_WAY_H
