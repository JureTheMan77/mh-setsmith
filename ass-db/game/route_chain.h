//
// The way of a monster as a chain of stops. One area may be several of them, its next area can depend on where it came from.
//

#ifndef MHFU_ASS_DB_ROUTE_CHAIN_H
#define MHFU_ASS_DB_ROUTE_CHAIN_H

#include <cstddef>
#include <vector>

#include "route_way.h"

namespace game {
    struct route_turn {
        std::size_t to; // the number of a stop
        double chance; // those out of one stop are 1 together

        bool operator==(const route_turn&) const = default;
    };

    struct route_stop {
        int area;
        std::vector<route_turn> turns = {}; // the most likely first, nothing where it stays

        bool operator==(const route_stop&) const = default;
    };

    // the first stop is where it begins
    using route_chain = std::vector<route_stop>;

    // The fewest stops that lead through the same areas with the same chances. Two ways part only where somebody can see it.
    [[nodiscard]] route_chain shortest_chain(const route_chain& whole);

    // Without the stops it leaves for good, but with the way out of an area it never comes back to. All of it when it stays somewhere in the end or its first steps choose one of several rounds.
    [[nodiscard]] route_chain lasting_chain(const route_chain& whole);

    // whether it stays somewhere in the end
    [[nodiscard]] bool has_end(const route_chain& chain);

    // these areas in this order
    [[nodiscard]] route_chain chain_of(const std::vector<int>& areas, bool returns);

    // every way between two areas in the long run, the most likely first
    [[nodiscard]] std::vector<route_way> ways_of(const route_chain& chain);
}

#endif //MHFU_ASS_DB_ROUTE_CHAIN_H
