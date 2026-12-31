//
// How the user looks at the maps of the zones, until the program ends
//

#ifndef SETSMITH_ZONE_VIEW_H
#define SETSMITH_ZONE_VIEW_H

#include <set>

#include "map_mark.h"

struct zone_view {
    std::set<map_layer> layers{map_layer::gathering, map_layer::veggie_elder};
    int zoom = 0; // 0 as large as it fits
};

#endif //SETSMITH_ZONE_VIEW_H
