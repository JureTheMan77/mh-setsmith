//
// An icon on the map of a zone and what its tooltip tells
//

#ifndef SETSMITH_MAP_MARK_H
#define SETSMITH_MAP_MARK_H

#include <QPointF>

#include "shown_sheet.h"
#include "thing_look.h"

enum class map_layer { gathering, large_monsters, small_monsters, veggie_elder };

struct map_mark {
    map_layer layer;
    int id; // of the point or the monster, the number of the place of the Veggie Elder
    int area;
    QPointF spot; // on the picture of the game
    thing_look look;
    shown_sheet told;
};

#endif //SETSMITH_MAP_MARK_H
