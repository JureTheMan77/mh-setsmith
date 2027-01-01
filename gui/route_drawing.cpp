#include "route_drawing.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <map>
#include <ranges>

#include <QPixmap>

#include "route_arrow.h"

namespace {
    // far apart on the dark ground of the map
    constexpr std::array COLOURS{QColor(255, 184, 64), QColor(84, 200, 250), QColor(244, 124, 206), QColor(140, 222, 110), QColor(190, 160, 255), QColor(255, 130, 110)};
    constexpr QColor SHADOW(0, 0, 0, 150);
    constexpr QColor NEST_GROUND(20, 22, 26, 220);

    constexpr double ROOM_AT_START = 5;
    constexpr double ROOM_AT_END = 3;
    constexpr double LANE = 18; // twice the gap between two arrows that go the same way
    constexpr double NEAR = 6; // on the picture of the game
    constexpr double SMALL_STOP = 2.5;
    constexpr double LARGE_STOP = 9; // for all of its time
    constexpr int SIGN_SIZE = 16;
    constexpr double SIGN_DOT = 5;
    constexpr int CORNER = 3;

    QPointF point_of(const user_data::picture_spot& spot) {
        return {spot.get_x(), spot.get_y()};
    }

    QRectF stop_place(const map_route::stop& one, const double zoom) {
        const double size = std::lerp(SMALL_STOP, LARGE_STOP, std::sqrt(one.share));
        return {one.spot * zoom - QPointF(size, size), QSizeF(2 * size, 2 * size)};
    }

    bool is_near(const QPointF& one, const QPointF& other) {
        return std::hypot(one.x() - other.x(), one.y() - other.y()) < NEAR;
    }
}

QColor route_drawing::colour_of(const std::size_t number) {
    return COLOURS.at(number % COLOURS.size());
}

map_route route_drawing::on_map(const user_data::creature_route& route, const int creature_id, const std::set<int>& starts, const std::size_t number) {
    map_route out{creature_id, starts, colour_of(number), {}, {}, {}};
    for (const user_data::route_stay& stay : route.get_stays()) {
        out.stops.push_back({point_of(stay.get_spot()), stay.get_share()});
    }
    const auto spot_of = [&route](const int area) { return point_of(std::ranges::find(route.get_stays(), area, &user_data::route_stay::get_area)->get_spot()); };
    // against the likeliest way out of the same area
    std::map<int, double> most;
    for (const user_data::route_way& way : route.get_ways()) {
        double& chance = most[way.get_from()];
        chance = std::max(chance, way.get_chance());
    }
    for (const user_data::route_way& way : route.get_ways()) {
        out.arrows.push_back({spot_of(way.get_from()), spot_of(way.get_to()), way.get_chance() / most.at(way.get_from()), way.get_chance()});
    }
    if (const auto& nest = route.get_sleep().get_nest()) {
        out.nest = point_of(nest->get_spot());
    }
    return out;
}

QIcon route_drawing::sign(const std::size_t number, const qreal ratio) {
    QPixmap out(QSize(SIGN_SIZE, SIGN_SIZE) * ratio);
    out.setDevicePixelRatio(ratio);
    out.fill(Qt::transparent);
    QPainter painter(&out);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(SHADOW, 1));
    painter.setBrush(colour_of(number));
    painter.drawEllipse(QPointF(SIGN_SIZE, SIGN_SIZE) / 2, SIGN_DOT, SIGN_DOT);
    return out;
}

std::vector<route_drawing::laid_arrow> route_drawing::lay(const std::vector<map_route>& routes, const std::set<std::size_t>& hidden, const std::vector<QRectF>& signs, const double zoom) {
    std::vector<laid_arrow> out;
    std::vector<QPolygonF> taken{signs.begin(), signs.end()};
    std::vector<map_route::arrow> before; // the hidden ones too, the others stay where they are
    for (std::size_t number = 0; number < routes.size(); number++) {
        const map_route& route = routes[number];
        for (const map_route::arrow& one : route.arrows) {
            const auto beside = std::ranges::count_if(before, [&one](const map_route::arrow& other) { return is_near(one.from, other.from) && is_near(one.to, other.to); });
            const QPointF way = (one.to - one.from) * zoom;
            const double bend = route_arrow::BEND + static_cast<double>(beside) * LANE / std::max(1.0, std::hypot(way.x(), way.y()));
            const route_arrow curve(one.from * zoom, one.to * zoom, ROOM_AT_START, ROOM_AT_END, bend);
            if (!hidden.contains(number) && curve.has_room()) {
                out.push_back({&route, curve, one.weight, route_arrow::chance_text(one.chance), {}});
            }
        }
        before.append_range(route.arrows);
        if (!hidden.contains(number)) {
            std::ranges::transform(route.stops, std::back_inserter(taken), [zoom](const map_route::stop& one) { return QPolygonF(stop_place(one, zoom)); });
        }
    }
    std::ranges::stable_sort(out, {}, &laid_arrow::weight);
    // the short ones have the least choice
    std::vector<laid_arrow*> order;
    std::ranges::transform(out, std::back_inserter(order), [](laid_arrow& one) { return &one; });
    std::ranges::stable_sort(order, {}, [](const laid_arrow* const one) { return one->curve.length(); });
    std::vector<QPolygonF> heads;
    for (laid_arrow* const one : order) {
        one->head = one->curve.free_head(one->weight, heads, taken);
        heads.push_back(one->head);
    }
    return out;
}

void route_drawing::draw(QPainter& painter, const std::vector<laid_arrow>& arrows) {
    for (const laid_arrow& one : arrows) {
        one.curve.draw_line(painter, one.route->colour, one.weight);
    }
}

void route_drawing::draw_stops(QPainter& painter, const map_route& route, const double zoom) {
    painter.setPen(QPen(SHADOW, 1));
    painter.setBrush(route.colour);
    for (const map_route::stop& one : route.stops) {
        painter.drawEllipse(stop_place(one, zoom));
    }
}

void route_drawing::draw_heads(QPainter& painter, const std::vector<laid_arrow>& arrows) {
    for (const laid_arrow& one : arrows) {
        route_arrow::draw_head(painter, one.head, one.route->colour);
    }
}

std::vector<arrow_label> route_drawing::labels(const std::vector<laid_arrow>& arrows, const std::vector<QRectF>& icons, const std::vector<QRectF>& signs, const QFont& font) {
    std::vector<route_arrow> curves;
    std::vector<QSizeF> sizes;
    std::vector<arrow_label> all;
    std::vector<QRectF> kept = signs; // never under a label
    for (const laid_arrow& one : arrows) {
        kept.push_back(one.head.boundingRect());
        if (!one.chance.isEmpty()) {
            curves.push_back(one.curve);
            sizes.push_back(route_arrow::label_size(one.chance, font));
            all.push_back({{}, one.chance, one.route->colour});
        }
    }
    const std::vector<QRectF> places = route_arrow::label_places(curves, sizes, kept, icons);
    std::vector<arrow_label> out;
    for (std::size_t number = 0; number < all.size(); number++) {
        const auto covers = [&](const QRectF& other) { return other.intersects(places[number]); };
        if (std::ranges::none_of(out, covers, &arrow_label::place) && std::ranges::none_of(kept, covers)) {
            all[number].place = places[number];
            out.push_back(std::move(all[number]));
        }
    }
    return out;
}

void route_drawing::draw_nest(QPainter& painter, const QRectF& place, const QColor& colour, const QPixmap& icon) {
    painter.setPen(QPen(colour, 2));
    painter.setBrush(NEST_GROUND);
    painter.drawRoundedRect(place.adjusted(1, 1, -1, -1), CORNER, CORNER);
    const QSizeF size = icon.deviceIndependentSize();
    painter.drawPixmap(place.center() - QPointF(size.width(), size.height()) / 2, icon);
}
