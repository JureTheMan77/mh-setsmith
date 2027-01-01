//
// How the user looks at the maps of the zones, until the program ends
//

#ifndef SETSMITH_ZONE_VIEW_H
#define SETSMITH_ZONE_VIEW_H

#include <map>
#include <optional>
#include <set>

#include <QSize>

#include "map_mark.h"

// as large as the user pulled them, the others are as large as they fit
struct zone_frames {
    std::optional<QSize> map{};
    std::map<int, QSize> chains{}; // by the route
};

struct zone_view {
    std::set<map_layer> layers{map_layer::gathering, map_layer::veggie_elder};
    int zoom = 0; // 0 as large as it fits
    std::optional<int> zone{}; // the last one chosen for a material or a monster
    zone_frames frames{};
};

#endif //SETSMITH_ZONE_VIEW_H
