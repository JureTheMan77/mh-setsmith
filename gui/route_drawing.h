//
// Draws the ways of monsters over the map of a zone, each in its own colour
//

#ifndef SETSMITH_ROUTE_DRAWING_H
#define SETSMITH_ROUTE_DRAWING_H

#include <cstddef>

#include <QIcon>
#include <QPainter>

#include "map_route.h"
#include "reference/creature_route.h"

namespace route_drawing {
    // the colour is that of its number among those on the map
    [[nodiscard]] map_route on_map(const user_data::creature_route& route, std::size_t number);

    // stands for the colour in front of a text
    [[nodiscard]] QIcon sign(std::size_t number, qreal ratio);

    // the picture is larger by the zoom
    void draw(QPainter& painter, const map_route& route, double zoom);

    // a frame in the colour of the monster around the icon, which tells that it sleeps there
    void draw_nest(QPainter& painter, const QRectF& place, const QColor& colour, const QPixmap& icon);
}

#endif //SETSMITH_ROUTE_DRAWING_H
