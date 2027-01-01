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

    struct laid_arrow {
        const map_route* route;
        route_arrow curve;
        double weight;
        QString chance; // empty for the only way out of an area
        QPolygonF head;
    };

    // The arrows of all routes but the hidden ones on a picture larger by the zoom, the likely ones last. Two that go the same way are beside each other, the heads beside each other, the stops and the signs.
    [[nodiscard]] std::vector<laid_arrow> lay(const std::vector<map_route>& routes, const std::set<std::size_t>& hidden, const std::vector<QRectF>& signs, double zoom);

    // without their heads, those go over the icons
    void draw(QPainter& painter, const std::vector<laid_arrow>& arrows);
    void draw_stops(QPainter& painter, const map_route& route, double zoom);
    void draw_heads(QPainter& painter, const std::vector<laid_arrow>& arrows);

    // The chances in the middle of the arrows, beside the icons where that is possible. None for the only way out of an area and where it would cover another one, a head or a sign.
    [[nodiscard]] std::vector<arrow_label> labels(const std::vector<laid_arrow>& arrows, const std::vector<QRectF>& icons, const std::vector<QRectF>& signs, const QFont& font);

    // a frame in the colour of the monster around the icon, which tells that it sleeps there
    void draw_nest(QPainter& painter, const QRectF& place, const QColor& colour, const QPixmap& icon);
}

#endif //SETSMITH_ROUTE_DRAWING_H
