//
// Draws the ways of monsters over the map of a zone, each in its own colour
//

#ifndef SETSMITH_ROUTE_DRAWING_H
#define SETSMITH_ROUTE_DRAWING_H

#include <cstddef>
#include <set>
#include <vector>

#include <QIcon>
#include <QPainter>

#include "map_route.h"
#include "reference/creature_route.h"
#include "route_arrow.h"

namespace route_drawing {
    [[nodiscard]] QColor colour_of(std::size_t number);

    // the colour is that of its number among those on the map, the monster is in the areas when the quest begins
    [[nodiscard]] map_route on_map(const user_data::creature_route& route, int creature_id, const std::set<int>& starts, std::size_t number);

    // stands for the colour in front of a text
    [[nodiscard]] QIcon sign(std::size_t number, qreal ratio);

    // the picture is larger by the zoom
    void draw(QPainter& painter, const map_route& route, double zoom);

    // The chances in the middle of the arrows, beside the icons where that is possible. None for the only way out of an area and where it would cover another one or a sign.
    [[nodiscard]] std::vector<arrow_label> labels(const std::vector<const map_route*>& routes, const std::vector<QRectF>& icons, const std::vector<QRectF>& signs, double zoom, const QFont& font);

    // a frame in the colour of the monster around the icon, which tells that it sleeps there
    void draw_nest(QPainter& painter, const QRectF& place, const QColor& colour, const QPixmap& icon);
}

#endif //SETSMITH_ROUTE_DRAWING_H
