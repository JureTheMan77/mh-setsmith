#include "route_chain_view.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <ranges>

#include <QEvent>
#include <QFontMetricsF>
#include <QPainter>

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

    constexpr std::array ZOOMS{1.0, 1.25, 1.6, 2.0, 2.5, 3.2, 4.0};
    constexpr double MOST_FIRST_SCALE = 1.5; // a short chain is not blown up
    constexpr int FRAME = 480;
    // in a frame of the user it is always whole
    constexpr double LEAST_SCALE = 0.25;
    constexpr double MOST_SCALE = 4;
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
        for (const user_data::route_turn& turn : one.get_turns()) {
            const bool has_back = std::ranges::contains(chain.at(turn.get_to()).get_turns(), number, &user_data::route_turn::get_to);
            turns.push_back({number, turn.get_to(), turn.get_chance(), has_back});
        }
        const bool is_nest = route.get_sleep().get_nest() && route.get_sleep().get_nest()->get_area() == one.get_area();
        stops.push_back({name, places[number], is_nest, std::nullopt});
        if (one.get_turns().size() > 1) {
            std::vector<user_data::route_turn> ways = one.get_turns();
            std::ranges::stable_sort(ways, std::ranges::greater(), &user_data::route_turn::get_chance);
            std::vector<sheet_line> choices;
            for (const user_data::route_turn& way : ways) {
                choices.emplace_back(std::nullopt, zone_words::area_name(zone, chain.at(way.get_to()).get_area()), route_arrow::chance_text(way.get_chance()));
            }
            stops.back().choices.emplace(std::vector{sheet_line(std::nullopt, zone_words::area_name(zone, one.get_area()))}, std::vector{sheet_part(qtTrId("zone.goes-to"), std::move(choices))});
        }
    }
    take_frame();
    renew_buttons();
}

void route_chain_view::take_frame() {
    const QPointF middle = (QRectF(rect()).center() + get_offset()) / scale();
    laid = laid_size();
    const double across = (frame_width() - BESIDE) / laid.width();
    first_scale = get_chosen_frame() ? std::clamp(std::min(across, get_chosen_frame()->height() / laid.height()), LEAST_SCALE, MOST_SCALE) : std::clamp(across, 1.0, MOST_FIRST_SCALE);
    setFixedSize(sizeHint());
    move_to(middle * scale() - QRectF(rect()).center());
}

int route_chain_view::frame_width() const {
    const int wanted = get_chosen_frame() ? get_chosen_frame()->width() : FRAME;
    return get_room() > 0 ? std::min(get_room(), wanted) : wanted;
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
    return get_room() > 0 && down < across && across * SHORTEST_ARROW * stop_size({}).height() > get_room() - BESIDE - 2 * EDGE - wide;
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
    const double has = get_room() > 0 && across > 0 ? (get_room() - BESIDE - 2 * EDGE - wide) / across : ARROW * high;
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
    return {std::ceil(right + EDGE), std::ceil(bottom + EDGE)};
}

double route_chain_view::scale() const {
    return first_scale * get_zoom();
}

QSizeF route_chain_view::full_size() const {
    return laid * scale() + QSizeF(BESIDE, 0);
}

QSize route_chain_view::sizeHint() const {
    return {frame_width(), get_chosen_frame() ? get_chosen_frame()->height() : std::clamp(static_cast<int>(std::ceil(laid.height() * first_scale)), LEAST_HEIGHT, MOST_ROOM)};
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
    const QPointF on_chain = (kept + get_offset()) / scale();
    step = nearer ? step + 1 : step - 1;
    renew_buttons();
    move_to(on_chain * scale() - kept);
}

QRectF route_chain_view::in_view(const QRectF& place) const {
    return {place.topLeft() * scale() - get_offset(), place.size() * scale()};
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
    painter.scale(scale(), scale());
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
        painter.setPen(QPen(colour, one.choices ? THICK_FRAME : THIN_FRAME));
        painter.setBrush(one.is_nest ? colour : STOP_GROUND);
        painter.drawRoundedRect(places[number], round, round);
        painter.setPen(one.is_nest ? GROUND : STOP_TEXT);
        painter.drawText(places[number], Qt::AlignCenter, one.name);
    }
    route_arrow::draw_labels(painter, laid_labels(), font());
}

std::optional<std::pair<shown_sheet, QRect>> route_chain_view::sheet_at(const QPoint& at) const {
    const std::vector<QRectF> places = stop_places();
    const auto under = std::ranges::find_if(places, [&](const QRectF& one) { return one.contains(at); });
    if (under == places.end()) {
        return std::nullopt;
    }
    const stop& one = stops.at(static_cast<std::size_t>(under - places.begin()));
    return one.choices ? std::optional(std::pair(*one.choices, under->toAlignedRect())) : std::nullopt;
}

bool route_chain_view::event(QEvent* event) {
    if (event->type() == QEvent::FontChange) {
        take_frame();
    }
    return QWidget::event(event);
}
