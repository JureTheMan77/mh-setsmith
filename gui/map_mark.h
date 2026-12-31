//
// An icon on the map of a zone
//

#ifndef SETSMITH_MAP_MARK_H
#define SETSMITH_MAP_MARK_H

#include <QPointF>
#include <QString>

#include "thing_look.h"

enum class map_layer { gathering, large_monsters, small_monsters };

struct map_mark {
    map_layer layer;
    int id; // of the point or the monster
    QPointF spot; // on the picture of the game
    thing_look look;
    QString tip;
};

#endif //SETSMITH_MAP_MARK_H
