#include "route_chain_view.h"

#include <algorithm>
#include <array>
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

    constexpr std::array ZOOMS{1.0, 1.5, 2.0, 3.0, 4.0};
    // the buttons for the zoom have their own room beside the chain
    constexpr int BESIDE = zoomed_widget::BUTTON + zoomed_widget::BUTTON_GAP;
    constexpr int LEAST_HEIGHT = 2 * zoomed_widget::BUTTON + 3 * zoomed_widget::BUTTON_GAP;

    // from the middle of a stop to its edge, it is round at both sides
    double reach(const QRectF& stop, const QPointF& way) {
        const double length = std::hypot(way.x(), way.y());
        const double flat = (stop.width() - stop.height()) / 2;
        return stop.height() / 2 + (length > 0 ? flat * std::abs(way.x()) / length : 0) + ROOM;
    }
}

route_chain_view::route_chain_view(const user_data::zone_page& zone, const user_data::creature_route& route, const QColor& colour, QWidget* parent) : zoomed_widget(parent), colour(colour) {
    setObjectName("route_chain");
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
        const bool is_nest = route.get_sleep().get_nest() && route.get_sleep().get_nest()->get_area() == one.get_area();
        stops.push_back({name, places[number], is_nest, choices.size() > 1 ? qtTrId("zone.next-from").arg(name, choices.join(u", "_s)) : QString()});
    }
    setFixedSize(sizeHint());
    renew_buttons();
}

void route_chain_view::fit(const int room) {
    if (room != widest) {
        widest = room;
        setFixedSize(sizeHint());
        move_to(get_offset());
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
    return widest > 0 && down < across && across * SHORTEST_ARROW * stop_size({}).height() > widest - BESIDE - 2 * EDGE - wide;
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
    const double has = widest > 0 && across > 0 ? (widest - BESIDE - 2 * EDGE - wide) / across : ARROW * high;
    return std::clamp(has, SHORTEST_ARROW * high, ARROW * high);
}

std::vector<QRectF> route_chain_view::laid_stops() const {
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

QSizeF route_chain_view::laid_size() const {
    double right = 0;
    double bottom = 0;
    // a label may lie outside of the stops
    const std::vector<arrow_label> told = laid_labels();
    for (const QRectF& one : laid_stops()) {
        right = std::max(right, one.right());
        bottom = std::max(bottom, one.bottom());
    }
    for (const arrow_label& one : told) {
        right = std::max(right, one.place.right());
        bottom = std::max(bottom, one.place.bottom());
    }
    return {std::ceil(right + EDGE) + BESIDE, std::max<double>(LEAST_HEIGHT, std::ceil(bottom + EDGE))};
}

QSizeF route_chain_view::full_size() const {
    return laid_size() * get_zoom();
}

QSize route_chain_view::sizeHint() const {
    const QSize all = full_size().toSize();
    // the buttons stay where they are from the first step on
    return step == 0 ? all : QSize(widest > 0 ? std::min(widest, MOST_ROOM) : MOST_ROOM, std::min(all.height(), MOST_ROOM));
}

double route_chain_view::get_zoom() const {
    return ZOOMS.at(step);
}

bool route_chain_view::can_step(const bool nearer) const {
    return nearer ? step + 1 < ZOOMS.size() : step > 0;
}

void route_chain_view::step_zoom(const bool nearer, const QPointF& kept) {
    if (!can_step(nearer)) {
        return;
    }
    const QPointF laid = (kept + get_offset()) / get_zoom();
    step = nearer ? step + 1 : step - 1;
    setFixedSize(sizeHint());
    renew_buttons();
    move_to(laid * get_zoom() - kept);
}

QRectF route_chain_view::in_view(const QRectF& laid) const {
    return {laid.topLeft() * get_zoom() - get_offset(), laid.size() * get_zoom()};
}

std::vector<QRectF> route_chain_view::stop_places() const {
    std::vector<QRectF> out = laid_stops();
    std::ranges::transform(out, out.begin(), [this](const QRectF& one) { return in_view(one); });
    return out;
}

std::vector<arrow_label> route_chain_view::labels() const {
    std::vector<arrow_label> out = laid_labels();
    for (arrow_label& one : out) {
        one.place = in_view(one.place);
    }
    return out;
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

std::vector<arrow_label> route_chain_view::laid_labels() const {
    const std::vector<QRectF> places = laid_stops();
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
    painter.translate(-get_offset());
    painter.scale(get_zoom(), get_zoom());
    const std::vector<QRectF> places = laid_stops();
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
    route_arrow::draw_labels(painter, laid_labels(), font());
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
