#include "route_chain_view.h"

#include <algorithm>
#include <cmath>
#include <ranges>

#include <QFontMetricsF>
#include <QHelpEvent>
#include <QPainter>
#include <QStringList>
#include <QToolTip>

#include "chain_places.h"
#include "zone_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    // the same as under the map, the colours of the routes are made for it
    constexpr QColor GROUND(20, 22, 26);
    constexpr QColor STOP_GROUND(48, 52, 60);
    constexpr QColor STOP_TEXT(240, 240, 240);

    constexpr double CORNER = 6;
    constexpr double EDGE = 8; // between the frame and the stops
    constexpr double STOP_SIDE = 5; // beside the name of an area
    constexpr double ROOM = 3; // between a stop and an arrow
    constexpr double ARROW = 2.1; // as long as a stop is high
    constexpr double SHORTEST_ARROW = 1.5;
    constexpr double THIN_FRAME = 1.5;
    constexpr double THICK_FRAME = 3; // where it has a choice

    // from the middle of a stop to its edge, it is round at both sides
    double reach(const QRectF& stop, const QPointF& way) {
        const double length = std::hypot(way.x(), way.y());
        const double flat = (stop.width() - stop.height()) / 2;
        return stop.height() / 2 + (length > 0 ? flat * std::abs(way.x()) / length : 0) + ROOM;
    }
}

route_chain_view::route_chain_view(const user_data::zone_page& zone, const user_data::creature_route& route, const QColor& colour, QWidget* parent) : QWidget(parent), colour(colour) {
    setObjectName("route_chain");
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    const std::vector<user_data::route_stop>& chain = route.get_chain();
    const std::vector<QPointF> places = chain_places::places_of(chain);
    for (std::size_t number = 0; number < chain.size(); number++) {
        const user_data::route_stop& one = chain[number];
        const QString name = zone_words::short_name(zone, one.get_area());
        QStringList choices;
        for (const user_data::route_turn& turn : one.get_turns()) {
            const bool has_back = std::ranges::contains(chain.at(turn.get_to()).get_turns(), number, &user_data::route_turn::get_to);
            turns.push_back({number, turn.get_to(), turn.get_chance(), has_back});
            choices << qtTrId("zone.next-area").arg(route_arrow::chance_text(turn.get_chance()), zone_words::short_name(zone, chain.at(turn.get_to()).get_area()));
        }
        const bool is_nest = route.get_nest() && route.get_nest()->get_area() == one.get_area();
        stops.push_back({name, places[number], is_nest, choices.size() > 1 ? qtTrId("zone.next-from").arg(name, choices.join(u", "_s)) : QString()});
    }
}

void route_chain_view::fit(const int room) {
    if (room != widest) {
        widest = room;
        updateGeometry();
        update();
    }
}

QSizeF route_chain_view::stop_size(const QString& name) const {
    const QFontMetricsF metrics(font());
    const double height = std::ceil(metrics.height()) + 3;
    return {std::max(height, metrics.horizontalAdvance(name) + 2 * STOP_SIDE), height};
}

bool route_chain_view::is_standing() const {
    double across = 0;
    double down = 0;
    double wide = 0;
    for (const stop& one : stops) {
        across = std::max(across, one.place.x());
        down = std::max(down, one.place.y());
        wide = std::max(wide, stop_size(one.name).width());
    }
    return widest > 0 && down < across && across * SHORTEST_ARROW * stop_size({}).height() > widest - 2 * EDGE - wide;
}

QPointF route_chain_view::place_of(const stop& one) const {
    return is_standing() ? one.place.transposed() : one.place;
}

double route_chain_view::unit() const {
    const double high = stop_size({}).height();
    double across = 0;
    double wide = 0;
    for (const stop& one : stops) {
        across = std::max(across, place_of(one).x());
        wide = std::max(wide, stop_size(one.name).width());
    }
    const double has = widest > 0 && across > 0 ? (widest - 2 * EDGE - wide) / across : ARROW * high;
    return std::clamp(has, SHORTEST_ARROW * high, ARROW * high);
}

std::vector<QRectF> route_chain_view::stop_places() const {
    const double arrow = unit();
    double wide = 0;
    for (const stop& one : stops) {
        wide = std::max(wide, stop_size(one.name).width());
    }
    std::vector<QRectF> out;
    for (const stop& one : stops) {
        const QSizeF size = stop_size(one.name);
        out.emplace_back(QPointF(EDGE + wide / 2, EDGE + size.height() / 2) + place_of(one) * arrow - QPointF(size.width(), size.height()) / 2, size);
    }
    return out;
}

QSize route_chain_view::sizeHint() const {
    double right = 0;
    double bottom = 0;
    // a label may lie outside of the stops
    const std::vector<arrow_label> told = labels();
    for (const QRectF& one : stop_places()) {
        right = std::max(right, one.right());
        bottom = std::max(bottom, one.bottom());
    }
    for (const arrow_label& one : told) {
        right = std::max(right, one.place.right());
        bottom = std::max(bottom, one.place.bottom());
    }
    return {static_cast<int>(std::ceil(right + EDGE)), static_cast<int>(std::ceil(bottom + EDGE))};
}

QSize route_chain_view::minimumSizeHint() const {
    return sizeHint();
}

route_arrow route_chain_view::arrow_of(const turn& one, const std::vector<QRectF>& places) const {
    const QRectF& from = places.at(one.from);
    const QRectF& to = places.at(one.to);
    const QPointF way = to.center() - from.center();
    return {from.center(), to.center(), reach(from, way), reach(to, way), one.has_back ? route_arrow::BEND : 0};
}

std::vector<arrow_label> route_chain_view::labels() const {
    const std::vector<QRectF> places = stop_places();
    std::vector<route_arrow> arrows;
    std::vector<QSizeF> sizes;
    std::vector<arrow_label> out;
    for (const turn& one : turns) {
        if (const QString text = route_arrow::chance_text(one.chance); !text.isEmpty()) {
            arrows.push_back(arrow_of(one, places));
            sizes.push_back(route_arrow::label_size(text, font()));
            out.push_back({{}, text, colour});
        }
    }
    const std::vector<QRectF> found = route_arrow::label_places(arrows, sizes, places);
    for (std::size_t number = 0; number < out.size(); number++) {
        out[number].place = found[number];
    }
    return out;
}

void route_chain_view::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(GROUND);
    painter.drawRoundedRect(rect(), CORNER, CORNER);
    const std::vector<QRectF> places = stop_places();
    // the likely ones over the others
    std::vector<turn> order = turns;
    std::ranges::stable_sort(order, {}, &turn::chance);
    for (const turn& one : order) {
        if (const route_arrow arrow = arrow_of(one, places); arrow.has_room()) {
            arrow.draw(painter, colour, one.chance);
        }
    }
    painter.setFont(font());
    for (std::size_t number = 0; number < stops.size(); number++) {
        // the area it sleeps in is filled
        const stop& one = stops[number];
        const double round = places[number].height() / 2;
        painter.setPen(QPen(colour, one.choices.isEmpty() ? THIN_FRAME : THICK_FRAME));
        painter.setBrush(one.is_nest ? colour : STOP_GROUND);
        painter.drawRoundedRect(places[number], round, round);
        painter.setPen(one.is_nest ? GROUND : STOP_TEXT);
        painter.drawText(places[number], Qt::AlignCenter, one.name);
    }
    route_arrow::draw_labels(painter, labels(), font());
}

bool route_chain_view::event(QEvent* event) {
    if (event->type() == QEvent::ToolTip) {
        const auto* help = static_cast<QHelpEvent*>(event);
        const std::vector<QRectF> places = stop_places();
        const auto under = std::ranges::find_if(places, [&](const QRectF& one) { return one.contains(help->pos()); });
        const QString words = under != places.end() ? stops.at(static_cast<std::size_t>(under - places.begin())).choices : QString();
        if (words.isEmpty()) {
            QToolTip::hideText();
            event->ignore();
        }
        else {
            QToolTip::showText(help->globalPos(), words, this, under->toAlignedRect());
        }
        return true;
    }
    if (event->type() == QEvent::FontChange) {
        updateGeometry();
    }
    return QWidget::event(event);
}
