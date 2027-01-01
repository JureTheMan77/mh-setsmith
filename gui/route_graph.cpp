#include "route_graph.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>

#include <QFontMetricsF>

#include "zone_words.h"

namespace {
    // the same as under the map, the colours of the routes are made for it
    constexpr QColor GROUND(20, 22, 26);
    constexpr QColor NODE_GROUND(48, 52, 60);
    constexpr QColor NODE_TEXT(240, 240, 240);

    constexpr double CORNER = 6;
    constexpr double EDGE = 4; // between the frame and the areas
    constexpr double NODE_SIDE = 5; // beside the name of an area
    constexpr double ROOM = 3; // between an area and an arrow
    constexpr double ROW = 44; // for areas in a line
    constexpr double SMALL_RING = 110;
    constexpr double RING = 160;
    constexpr std::size_t FEW = 4; // areas of a small ring

    // from the middle of the box to its edge
    double reach(const QRectF& box, const QPointF& way) {
        const double length = std::hypot(way.x(), way.y());
        if (length == 0) {
            return 0;
        }
        const double across = std::abs(way.x()) / length;
        const double down = std::abs(way.y()) / length;
        return std::min(across > 0 ? box.width() / 2 / across : box.height(), down > 0 ? box.height() / 2 / down : box.width()) + ROOM;
    }
}

route_graph::route_graph(const user_data::zone_page& zone, const user_data::creature_route& route, const QColor& colour) : colour(colour) {
    std::vector<int> areas;
    const auto add = [&areas](const int area) {
        if (!std::ranges::contains(areas, area)) {
            areas.push_back(area);
        }
    };
    std::ranges::for_each(route.get_round(), add);
    std::map<int, double> most;
    for (const user_data::route_way& way : route.get_ways()) {
        add(way.get_from());
        add(way.get_to());
        most[way.get_from()] = std::max(most[way.get_from()], way.get_chance());
    }
    for (std::size_t number = 0; number < areas.size(); number++) {
        const double angle = std::numbers::pi + 2 * std::numbers::pi * static_cast<double>(number) / static_cast<double>(areas.size());
        const bool is_nest = route.get_nest() && route.get_nest()->get_area() == areas[number];
        nodes.push_back({zone_words::short_name(zone, areas[number]), areas.size() == 1 ? QPointF() : QPointF(std::cos(angle), std::sin(angle)), is_nest});
    }
    const auto place_of = [&areas](const int area) { return static_cast<std::size_t>(std::ranges::find(areas, area) - areas.begin()); };
    for (const user_data::route_way& way : route.get_ways()) {
        edges.push_back({place_of(way.get_from()), place_of(way.get_to()), way.get_chance() / most.at(way.get_from()), way.get_chance()});
    }
}

int route_graph::get_height() const {
    return static_cast<int>(nodes.size() < 3 ? ROW : nodes.size() <= FEW ? SMALL_RING : RING);
}

std::vector<QRectF> route_graph::node_places(const QRectF& room, const QFont& font) const {
    const QFontMetricsF metrics(font);
    const double height = metrics.height() + 2;
    double widest = height;
    for (const node& one : nodes) {
        widest = std::max(widest, metrics.horizontalAdvance(one.name) + 2 * NODE_SIDE);
    }
    const double across = (room.width() - widest) / 2 - EDGE;
    const double down = (room.height() - height) / 2 - EDGE;
    std::vector<QRectF> out;
    for (const node& one : nodes) {
        const double width = std::max(height, metrics.horizontalAdvance(one.name) + 2 * NODE_SIDE);
        out.emplace_back(room.center() + QPointF(one.place.x() * across, one.place.y() * down) - QPointF(width, height) / 2, QSizeF(width, height));
    }
    return out;
}

route_arrow route_graph::arrow_of(const edge& one, const std::vector<QRectF>& places) const {
    const QRectF& from = places.at(one.from);
    const QRectF& to = places.at(one.to);
    const QPointF way = to.center() - from.center();
    return {from.center(), to.center(), reach(from, way), reach(to, way)};
}

std::vector<arrow_label> route_graph::labels(const QRectF& room, const QFont& font) const {
    const std::vector<QRectF> places = node_places(room, font);
    std::vector<route_arrow> arrows;
    std::vector<QSizeF> sizes;
    std::vector<arrow_label> out;
    for (const edge& one : edges) {
        const QString text = route_arrow::chance_text(one.chance);
        if (const route_arrow arrow = arrow_of(one, places); !text.isEmpty() && arrow.has_room()) {
            arrows.push_back(arrow);
            sizes.push_back(route_arrow::label_size(text, font));
            out.push_back({{}, text, colour});
        }
    }
    const std::vector<QRectF> found = route_arrow::label_places(arrows, sizes, places);
    for (std::size_t number = 0; number < out.size(); number++) {
        out[number].place = found[number];
    }
    return out;
}

void route_graph::draw(QPainter& painter, const QRectF& room, const QFont& font) const {
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(GROUND);
    painter.drawRoundedRect(room, CORNER, CORNER);
    const std::vector<QRectF> places = node_places(room, font);
    // the likely ones over the others
    std::vector<edge> order = edges;
    std::ranges::stable_sort(order, {}, &edge::weight);
    for (const edge& one : order) {
        if (const route_arrow arrow = arrow_of(one, places); arrow.has_room()) {
            arrow.draw(painter, colour, one.weight);
        }
    }
    painter.setFont(font);
    for (std::size_t number = 0; number < nodes.size(); number++) {
        // the area it sleeps in is filled
        const bool is_nest = nodes[number].is_nest;
        const double round = places[number].height() / 2;
        painter.setPen(QPen(colour, 1.5));
        painter.setBrush(is_nest ? colour : NODE_GROUND);
        painter.drawRoundedRect(places[number], round, round);
        painter.setPen(is_nest ? GROUND : NODE_TEXT);
        painter.drawText(places[number], Qt::AlignCenter, nodes[number].name);
    }
    route_arrow::draw_labels(painter, labels(room, font), font);
    painter.restore();
}
