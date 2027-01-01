//
// The way of a large monster through a map while no hunter is near it.
//

#ifndef MHFU_ASS_DB_CREATURE_ROUTE_H
#define MHFU_ASS_DB_CREATURE_ROUTE_H

#include <optional>
#include <string>
#include <vector>

#include "picture_spot.h"

namespace game {
    // areas are those of the map, 0 is the camp
    struct route_area {
        int area;
        double share; // of its time
        double x = 0; // the middle of its stay, in the area
        double z = 0;
        picture_spot spot = {};

        bool operator==(const route_area&) const = default;
    };

    struct route_way {
        int from;
        int to;
        double chance; // among the ways out of the same area

        bool operator==(const route_way&) const = default;
    };

    // where it sleeps when it has little health left
    struct route_nest {
        int area;
        double x;
        double z;
        picture_spot spot = {};
    };

    struct creature_route {
        int kind = 0;
        int map = 0;
        int room = 0; // where it starts
        std::string record = {}; // of the first quest that asks for it, as in quest_creature
        // from here on empty until somebody has followed it
        std::vector<int> round = {}; // the areas it usually goes through, in this order
        bool returns = false; // after the last one it begins again, otherwise it stays there
        std::vector<route_area> areas = {}; // the longest first
        std::vector<route_way> ways = {}; // the most likely first
        std::optional<route_nest> nest = {}; // nothing when it never goes to sleep by itself
    };
}

#endif //MHFU_ASS_DB_CREATURE_ROUTE_H
