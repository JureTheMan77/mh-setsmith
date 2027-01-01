#include "route_drawing.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

#include <QPixmap>

#include "route_arrow.h"

namespace {
    // far apart on the dark ground of the map
    constexpr std::array COLOURS{QColor(255, 184, 64), QColor(84, 200, 250), QColor(244, 124, 206), QColor(140, 222, 110), QColor(190, 160, 255), QColor(255, 130, 110)};
    constexpr QColor SHADOW(0, 0, 0, 150);
    constexpr QColor NEST_GROUND(20, 22, 26, 220);

    constexpr double ROOM_AT_START = 5;
    constexpr double ROOM_AT_END = 7;
    constexpr double SMALL_STOP = 2.5;
    constexpr double LARGE_STOP = 9; // for all of its time
    constexpr int SIGN_SIZE = 16;
    constexpr double SIGN_DOT = 5;
    constexpr int CORNER = 3;

    QPointF point_of(const user_data::picture_spot& spot) {
        return {spot.get_x(), spot.get_y()};
    }

    route_arrow arrow_at(const map_route::arrow& one, const double zoom) {
        return {one.from * zoom, one.to * zoom, ROOM_AT_START, ROOM_AT_END};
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
    if (route.get_nest()) {
        out.nest = point_of(route.get_nest()->get_spot());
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

void route_drawing::draw(QPainter& painter, const map_route& route, const double zoom) {
    // the likely ones over the others
    std::vector<map_route::arrow> order = route.arrows;
    std::ranges::stable_sort(order, {}, &map_route::arrow::weight);
    for (const map_route::arrow& one : order) {
        if (const route_arrow arrow = arrow_at(one, zoom); arrow.has_room()) {
            arrow.draw(painter, route.colour, one.weight);
        }
    }
    painter.setPen(QPen(SHADOW, 1));
    painter.setBrush(route.colour);
    for (const map_route::stop& one : route.stops) {
        const double size = std::lerp(SMALL_STOP, LARGE_STOP, std::sqrt(one.share));
        painter.drawEllipse(one.spot * zoom, size, size);
    }
}

std::vector<arrow_label> route_drawing::labels(const std::vector<const map_route*>& routes, const std::vector<QRectF>& icons, const std::vector<QRectF>& signs, const double zoom, const QFont& font) {
    std::vector<route_arrow> arrows;
    std::vector<QSizeF> sizes;
    std::vector<arrow_label> all;
    for (const map_route* route : routes) {
        for (const map_route::arrow& one : route->arrows) {
            const QString text = route_arrow::chance_text(one.chance);
            if (const route_arrow arrow = arrow_at(one, zoom); !text.isEmpty() && arrow.has_room()) {
                arrows.push_back(arrow);
                sizes.push_back(route_arrow::label_size(text, font));
                all.push_back({{}, text, route->colour});
            }
        }
    }
    std::vector<QRectF> fixed = icons;
    fixed.append_range(signs);
    const std::vector<QRectF> places = route_arrow::label_places(arrows, sizes, fixed);
    std::vector<arrow_label> out;
    for (std::size_t number = 0; number < all.size(); number++) {
        const auto covers = [&](const QRectF& other) { return other.intersects(places[number]); };
        if (std::ranges::none_of(out, covers, &arrow_label::place) && std::ranges::none_of(signs, covers)) {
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
