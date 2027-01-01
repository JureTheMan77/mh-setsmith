//
// Where the stops of the way of a monster are drawn: its rounds open, the arrows apart from each other
//

#ifndef SETSMITH_CHAIN_PLACES_H
#define SETSMITH_CHAIN_PLACES_H

#include <cstddef>
#include <vector>

#include <QPointF>

#include "reference/route_stop.h"

namespace chain_places {
    // One for every stop, wider than high, from the top left corner. An arrow is 1 long, longer where its chance is told. The same for the same chain.
    [[nodiscard]] std::vector<QPointF> places_of(const std::vector<user_data::route_stop>& chain);

    // pairs of arrows that go through each other
    [[nodiscard]] std::size_t crossings(const std::vector<user_data::route_stop>& chain, const std::vector<QPointF>& places);
}

#endif //SETSMITH_CHAIN_PLACES_H
