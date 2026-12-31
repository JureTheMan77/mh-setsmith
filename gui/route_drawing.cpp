#include "route_drawing.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numbers>

#include <QPainterPath>
#include <QPixmap>

namespace {
    // far apart on the dark ground of the map
    constexpr std::array COLOURS{QColor(255, 184, 64), QColor(84, 200, 250), QColor(244, 124, 206), QColor(140, 222, 110), QColor(190, 160, 255), QColor(255, 130, 110)};
    constexpr QColor SHADOW(0, 0, 0, 150);
    constexpr QColor NEST_GROUND(20, 22, 26, 220);

    constexpr double BEND = 0.18; // of the length, there and back do not cover each other
    constexpr double ROOM_AT_START = 5;
    constexpr double ROOM_AT_END = 7;
    constexpr double THIN = 1.5;
    constexpr double THICK = 4;
    constexpr double FAINT = 0.45;
    constexpr double HEAD = 7; // of the thinnest arrow
    constexpr int PARTS = 24; // of a curve
    constexpr double SMALL_STOP = 2.5;
    constexpr double LARGE_STOP = 9; // for all of its time
    constexpr int SIGN_SIZE = 16;
    constexpr double SIGN_DOT = 5;
    constexpr int CORNER = 3;

    QPointF point_of(const user_data::picture_spot& spot) {
        return {spot.get_x(), spot.get_y()};
    }

    void draw_arrow(QPainter& painter, const map_route::arrow& one, const QColor& colour, const double zoom) {
        const QPointF from = one.from * zoom;
        const QPointF to = one.to * zoom;
        const QPointF way = to - from;
        const double length = std::hypot(way.x(), way.y());
        if (length <= ROOM_AT_START + ROOM_AT_END) {
            return;
        }
        const QPointF bent = (from + to) / 2 + QPointF(-way.y(), way.x()) * BEND;
        const auto at = [&](const double part) { return from * (1 - part) * (1 - part) + bent * 2 * part * (1 - part) + to * part * part; };
        const double first = ROOM_AT_START / length;
        const double last = 1 - ROOM_AT_END / length;
        const double width = std::lerp(THIN, THICK, one.weight);
        const double head = HEAD + width;
        // the line ends inside of the head
        const double neck = std::max(first, last - 0.6 * head / length);
        QPainterPath line(at(first));
        for (int part = 1; part <= PARTS; part++) {
            line.lineTo(at(std::lerp(first, neck, part / static_cast<double>(PARTS))));
        }
        const QPointF tip = at(last);
        const QPointF along = tip - at(std::max(first, last - head / length));
        const double angle = std::atan2(along.y(), along.x());
        QPolygonF arrow_head{tip};
        for (const double side : {-1.0, 1.0}) {
            const double back = angle + std::numbers::pi - side * 0.5;
            arrow_head << tip + QPointF(std::cos(back), std::sin(back)) * head;
        }
        painter.setOpacity(std::lerp(FAINT, 1.0, one.weight));
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(SHADOW, width + 2, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin));
        painter.drawPath(line);
        painter.setBrush(colour);
        painter.setPen(QPen(SHADOW, 1));
        painter.drawPolygon(arrow_head);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(colour, width, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin));
        painter.drawPath(line);
        painter.setOpacity(1);
    }
}

map_route route_drawing::on_map(const user_data::creature_route& route, const std::size_t number) {
    map_route out{COLOURS.at(number % COLOURS.size()), {}, {}, {}};
    for (const user_data::route_stay& stay : route.get_stays()) {
        out.stops.push_back({point_of(stay.get_spot()), stay.get_share()});
    }
    const auto spot_of = [&route](const int area) { return point_of(std::ranges::find(route.get_stays(), area, &user_data::route_stay::get_area)->get_spot()); };
    // against the way it takes most often out of the same area
    std::map<int, int> most;
    for (const user_data::route_way& way : route.get_ways()) {
        int& times = most[way.get_from()];
        times = std::max(times, way.get_times());
    }
    for (const user_data::route_way& way : route.get_ways()) {
        out.arrows.push_back({spot_of(way.get_from()), spot_of(way.get_to()), way.get_times() / static_cast<double>(most.at(way.get_from()))});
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
    painter.setBrush(COLOURS.at(number % COLOURS.size()));
    painter.drawEllipse(QPointF(SIGN_SIZE, SIGN_SIZE) / 2, SIGN_DOT, SIGN_DOT);
    return out;
}

void route_drawing::draw(QPainter& painter, const map_route& route, const double zoom) {
    // the frequent ones over the others
    for (auto one = route.arrows.rbegin(); one != route.arrows.rend(); ++one) {
        draw_arrow(painter, *one, route.colour, zoom);
    }
    painter.setPen(QPen(SHADOW, 1));
    painter.setBrush(route.colour);
    for (const map_route::stop& one : route.stops) {
        const double size = std::lerp(SMALL_STOP, LARGE_STOP, std::sqrt(one.share));
        painter.drawEllipse(one.spot * zoom, size, size);
    }
}

void route_drawing::draw_nest(QPainter& painter, const QRectF& place, const QColor& colour, const QPixmap& icon) {
    painter.setPen(QPen(colour, 2));
    painter.setBrush(NEST_GROUND);
    painter.drawRoundedRect(place.adjusted(1, 1, -1, -1), CORNER, CORNER);
    const QSizeF size = icon.deviceIndependentSize();
    painter.drawPixmap(place.center() - QPointF(size.width(), size.height()) / 2, icon);
}
