//
// The way of a monster as the map of a zone draws it
//

#ifndef SETSMITH_MAP_ROUTE_H
#define SETSMITH_MAP_ROUTE_H

#include <optional>
#include <set>
#include <vector>

#include <QColor>
#include <QPointF>

// places on the picture of the game
struct map_route {
    struct arrow {
        QPointF from;
        QPointF to;
        double weight; // the most likely one out of its area has 1
        double chance; // all out of one area are 1 together
    };

    struct stop {
        QPointF spot;
        double share; // of its time
    };

    int creature_id;
    std::set<int> starts; // areas
    QColor colour;
    std::vector<stop> stops;
    std::vector<arrow> arrows;
    std::optional<QPointF> nest;
};

#endif //SETSMITH_MAP_ROUTE_H
