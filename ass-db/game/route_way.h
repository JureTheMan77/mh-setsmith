//
// A way of a monster from one area into the next.
//

#ifndef MHFU_ASS_DB_ROUTE_WAY_H
#define MHFU_ASS_DB_ROUTE_WAY_H

namespace game {
    struct route_way {
        int from;
        int to;
        double chance; // among the ways out of the same area

        bool operator==(const route_way&) const = default;
    };
}

#endif //MHFU_ASS_DB_ROUTE_WAY_H
