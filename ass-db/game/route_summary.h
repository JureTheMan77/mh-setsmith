//
// What the areas a monster was in say about its way.
//

#ifndef MHFU_ASS_DB_ROUTE_SUMMARY_H
#define MHFU_ASS_DB_ROUTE_SUMMARY_H

#include <vector>

#include "creature_route.h"

namespace game {
    struct area_visit {
        int area;
        int frames;
        double x = 0; // the middle of its stay
        double z = 0;
    };

    // the round and the areas of a walk but not its ways, no area follows itself
    [[nodiscard]] creature_route summary_of(const std::vector<area_visit>& walk);
}

#endif //MHFU_ASS_DB_ROUTE_SUMMARY_H
