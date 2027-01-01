//
// The ways of a monster without the map: its areas in a ring, in the order it goes through them
//

#ifndef SETSMITH_ROUTE_GRAPH_H
#define SETSMITH_ROUTE_GRAPH_H

#include <cstddef>
#include <vector>

#include <QColor>
#include <QFont>
#include <QPainter>
#include <QString>

#include "reference/creature_route.h"
#include "reference/zone_page.h"
#include "route_arrow.h"

class route_graph {
public:
    static constexpr int WIDTH = 250;
    static constexpr int LEAST_WIDTH = 132; // in a narrow panel

private:
    struct node {
        QString name;
        QPointF place; // from -1 to 1
        bool is_nest;
    };

    struct edge {
        std::size_t from;
        std::size_t to;
        double weight; // 1 for the likeliest way out of its area
        double chance;
    };

    QColor colour;
    std::vector<node> nodes;
    std::vector<edge> edges;

    [[nodiscard]] std::vector<QRectF> node_places(const QRectF& room, const QFont& font) const;
    [[nodiscard]] route_arrow arrow_of(const edge& one, const std::vector<QRectF>& places) const;

public:
    route_graph(const user_data::zone_page& zone, const user_data::creature_route& route, const QColor& colour);

    [[nodiscard]] int get_height() const;

    [[nodiscard]] std::size_t count_areas() const {
        return nodes.size();
    }

    // one on every arrow that is not the only way out of its area
    [[nodiscard]] std::vector<arrow_label> labels(const QRectF& room, const QFont& font) const;

    void draw(QPainter& painter, const QRectF& room, const QFont& font) const;
};

#endif //SETSMITH_ROUTE_GRAPH_H
