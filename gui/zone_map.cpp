#include "zone_map.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <map>
#include <ranges>
#include <utility>

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

#include "card_colours.h"
#include "route_drawing.h"
#include "spread.h"

namespace {
    constexpr double LEAST_ZOOM = 0.5; // two floors beside each other in a narrow panel
    constexpr int POINT_ICON = 16;
    constexpr int CREATURE_ICON = 24;
    // the numbers on the picture are white, the game shows them on a dark screen too
    constexpr QColor GROUND(44, 48, 54);
    constexpr QColor SECRET(222, 226, 232);
    constexpr int SECRET_ROOM = 14; // around the icons in it
    constexpr int CORNER = 6;
    constexpr int EDGE = 1; // of the ground around an icon
    constexpr int NEST_EDGE = 3;
    constexpr double START_FRAME = 2.5;
    constexpr double PALE = 0.3; // beside the sought ones
    constexpr int BADGE = 13;
    // from here on the icons are as large as the game has them
    constexpr double NEAR_ZOOM = 5;
    constexpr int LARGE_POINT_ICON = 24;
    constexpr int LARGE_CREATURE_ICON = 36;
    constexpr int LARGE_BADGE = 18;
    constexpr int WHEEL_STEP = 120;
}

zone_map::zone_map(const user_data::game_picture& picture_arg, std::vector<map_mark> marks_arg, const zone_view& view, QWidget* parent)
    : QWidget(parent), picture(QImage(reinterpret_cast<const uchar*>(picture_arg.get_pixels().data()), picture_arg.get_width(), picture_arg.get_height(), 4 * picture_arg.get_width(), QImage::Format_RGBA8888).copy()),
      marks(std::move(marks_arg)), layers(view.layers), wanted_zoom(view.zoom) {
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setFixedSize(sizeHint());
    place_marks();
}

QSizeF zone_map::full_size() const {
    return QSizeF(picture.size()) * zoom;
}

QSize zone_map::sizeHint() const {
    const QSize full = full_size().toSize();
    return room ? QSize(std::min(full.width(), *room), std::min(full.height(), *room)) : full;
}

double zone_map::fitting_zoom() const {
    const double all = std::max(LEAST_ZOOM, room.value_or(FITTING_ZOOM * picture.width()) / static_cast<double>(std::max(1, picture.width())));
    // a picture less than twice as large takes every pixel there is
    return all < 2 ? all : std::min(std::floor(all), static_cast<double>(FITTING_ZOOM));
}

void zone_map::fit(const int width) {
    const bool first = !room;
    const QPointF middle = (QRectF(rect()).center() + offset) / zoom;
    room = std::clamp(width, 1, MOST_ROOM);
    apply_zoom(wanted_zoom > 0 ? wanted_zoom : fitting_zoom(), {});
    move_to(middle * zoom - QRectF(rect()).center());
    if (first) {
        // what is looked for is in the middle of a map larger than its room
        QRectF places;
        for (const QRectF& one : sought_places()) {
            places = places.united(one);
        }
        move_to((places.isEmpty() ? QRectF(QPointF(), full_size()) : places.translated(offset)).center() - QRectF(rect()).center());
    }
}

void zone_map::apply_zoom(const double new_zoom, const QPointF& kept) {
    const QPointF on_picture = (kept + offset) / zoom;
    const bool other = !qFuzzyCompare(new_zoom, zoom);
    zoom = new_zoom;
    setFixedSize(sizeHint());
    if (other) {
        place_marks();
        Q_EMIT zoom_changed();
    }
    move_to(on_picture * zoom - kept);
}

void zone_map::move_to(const QPointF& new_offset) {
    const QSizeF most = full_size() - QSizeF(sizeHint());
    // whole pixels keep the icons sharp
    offset = QPointF(std::clamp(std::round(new_offset.x()), 0.0, std::max(0.0, std::floor(most.width()))), std::clamp(std::round(new_offset.y()), 0.0, std::max(0.0, std::floor(most.height()))));
    update();
}

bool zone_map::can_step(const bool nearer) const {
    return nearer ? zoom < MOST_ZOOM : zoom > 1;
}

void zone_map::step_zoom(const bool nearer, const QPointF& kept) {
    if (!can_step(nearer)) {
        return;
    }
    wanted_zoom = static_cast<int>(nearer ? std::floor(zoom) + 1 : std::ceil(zoom) - 1);
    apply_zoom(wanted_zoom, kept);
    Q_EMIT zoom_chosen(wanted_zoom);
}

std::optional<int> zone_map::number_of(const std::size_t mark) const {
    const auto found = std::ranges::find(sought, mark);
    return found != sought.end() ? std::optional(static_cast<int>(found - sought.begin()) + 1) : std::nullopt;
}

int zone_map::icon_size(const std::size_t mark) const {
    const bool of_monster = marks[mark].layer == map_layer::large_monsters || marks[mark].layer == map_layer::small_monsters;
    if (of_monster || number_of(mark)) {
        return zoom >= NEAR_ZOOM ? LARGE_CREATURE_ICON : CREATURE_ICON;
    }
    return zoom >= NEAR_ZOOM ? LARGE_POINT_ICON : POINT_ICON;
}

void zone_map::place_marks() {
    placed.clear();
    for (std::size_t number = 0; number < marks.size(); number++) {
        if (layers.contains(marks[number].layer)) {
            placed.push_back({number, {}});
        }
    }
    // the first ones stay where they are when others crowd them
    std::ranges::stable_sort(placed, {}, [this](const placed_mark& one) { return number_of(one.number).value_or(INT_MAX); });
    std::vector<QRectF> wanted;
    for (const placed_mark& one : placed) {
        const double size = icon_size(one.number) + 2 * EDGE;
        // whole pixels keep the icons sharp
        wanted.emplace_back(QPointF((marks[one.number].spot * zoom - QPointF(size / 2, size / 2)).toPoint()), QSizeF(size, size));
    }
    const std::vector<QRectF> places = spread(std::move(wanted), QRectF(QPointF(), full_size()));
    for (std::size_t number = 0; number < placed.size(); number++) {
        placed[number].place = places[number];
    }
    place_nests();
    update();
}

int zone_map::nest_size() const {
    return zoom >= NEAR_ZOOM ? LARGE_POINT_ICON : POINT_ICON;
}

void zone_map::place_nests() {
    std::vector<QRectF> wanted;
    for (const placed_mark& one : placed) {
        if (number_of(one.number) || marks[one.number].layer == map_layer::large_monsters) {
            wanted.push_back(one.place);
        }
    }
    nests.clear();
    const std::size_t monsters = wanted.size();
    const double size = nest_size() + 2 * NEST_EDGE;
    for (std::size_t number = 0; number < routes.size(); number++) {
        if (routes[number].nest && !hidden_routes.contains(number)) {
            nests.emplace_back(number, QRectF());
            wanted.emplace_back(QPointF((*routes[number].nest * zoom - QPointF(size / 2, size / 2)).toPoint()), QSizeF(size, size));
        }
    }
    const std::vector<QRectF> places = spread(std::move(wanted), QRectF(QPointF(), full_size()));
    for (std::size_t number = 0; number < nests.size(); number++) {
        nests[number].second = places[monsters + number];
    }
}

void zone_map::show_route(const std::size_t number, const bool shown) {
    if (shown ? hidden_routes.erase(number) > 0 : hidden_routes.insert(number).second) {
        place_nests();
        update();
    }
}

std::vector<QColor> zone_map::starts_at(const std::size_t mark) const {
    std::vector<QColor> out;
    for (std::size_t number = 0; number < routes.size(); number++) {
        if (!hidden_routes.contains(number) && marks[mark].layer == map_layer::large_monsters && marks[mark].id == routes[number].creature_id && routes[number].starts.contains(marks[mark].area)) {
            out.push_back(routes[number].colour);
        }
    }
    return out;
}

std::vector<std::vector<QRectF>> zone_map::start_places() const {
    std::vector<std::vector<QRectF>> out(routes.size());
    for (const placed_mark& one : placed) {
        const std::vector<QColor> colours = starts_at(one.number);
        for (std::size_t number = 0; number < routes.size(); number++) {
            if (std::ranges::contains(colours, routes[number].colour)) {
                out[number].push_back(one.place.translated(-offset));
            }
        }
    }
    return out;
}

std::vector<QRectF> zone_map::nest_places() const {
    std::vector<QRectF> out;
    for (const QRectF& one : nests | std::views::values) {
        out.push_back(one.translated(-offset));
    }
    return out;
}

void zone_map::seek(std::vector<std::size_t> wanted) {
    sought = std::move(wanted);
    place_marks();
}

std::vector<QRectF> zone_map::sought_places() const {
    std::map<int, QRectF> out;
    for (const placed_mark& one : placed) {
        if (const std::optional<int> number = number_of(one.number)) {
            out.emplace(*number, one.place.translated(-offset));
        }
    }
    const auto places = out | std::views::values;
    return {places.begin(), places.end()};
}

void zone_map::frame_secret(const QRectF& place) {
    secret = place;
    update();
}

void zone_map::show_routes(std::vector<map_route> new_routes, const QIcon& nest_icon) {
    routes = std::move(new_routes);
    hidden_routes.clear();
    nest = nest_icon;
    place_nests();
    update();
}

void zone_map::show_layer(const map_layer which, const bool shown) {
    if (shown ? layers.insert(which).second : layers.erase(which) > 0) {
        place_marks();
    }
}

bool zone_map::has_layer(const map_layer which) const {
    return std::ranges::contains(marks, which, &map_mark::layer);
}

void zone_map::choose(const std::optional<int> point_id) {
    chosen = point_id;
    update();
}

std::optional<QRectF> zone_map::place_of(const map_layer layer, const int id) const {
    const auto found = std::ranges::find_if(placed, [&](const placed_mark& one) { return marks[one.number].layer == layer && marks[one.number].id == id; });
    return found != placed.end() ? std::optional(found->place.translated(-offset)) : std::nullopt;
}

const zone_map::placed_mark* zone_map::mark_at(const QPointF& in_view) const {
    const QPointF at = in_view + offset;
    const auto found = std::ranges::find_if(placed, [&at](const placed_mark& one) { return one.place.contains(at); });
    return found != placed.end() ? &*found : nullptr;
}

std::optional<std::pair<shown_sheet, QRect>> zone_map::sheet_at(const QPoint& at) const {
    const placed_mark* under = mark_at(at);
    return under != nullptr ? std::optional(std::pair(marks[under->number].told, under->place.translated(-offset).toAlignedRect())) : std::nullopt;
}

void zone_map::draw_mark(QPainter& painter, const placed_mark& one) const {
    const map_mark& mark = marks[one.number];
    const std::optional<int> number = number_of(one.number);
    const QColor text = palette().color(QPalette::WindowText);
    QColor ground = palette().color(QPalette::Base);
    ground.setAlphaF(0.85F);
    const bool is_chosen = mark.layer == map_layer::gathering && mark.id == chosen;
    painter.setBrush(ground);
    painter.setPen(is_chosen || number ? QPen(highlight_colour(palette()), 2) : QPen(blended(ground, text, 0.4)));
    painter.drawRoundedRect(one.place.adjusted(0.5, 0.5, -0.5, -0.5), 3, 3);
    // one around the other, the first one is the innermost
    painter.setBrush(Qt::NoBrush);
    for (double around = 0; const QColor& colour : starts_at(one.number)) {
        painter.setPen(QPen(colour, START_FRAME));
        painter.drawRoundedRect(one.place.adjusted(1 - around, 1 - around, around - 1, around - 1), 3, 3);
        around += START_FRAME;
    }
    painter.drawPixmap(one.place.topLeft() + QPointF(EDGE, EDGE), mark.look.draw(icon_size(one.number), devicePixelRatioF()));
}

void zone_map::draw_number(QPainter& painter, const placed_mark& one, const int number) const {
    // in the corner, inside of the map
    const QString words = QString::number(number);
    const int height = zoom >= NEAR_ZOOM ? LARGE_BADGE : BADGE;
    QFont small = font();
    small.setPixelSize(height - 3);
    small.setBold(true);
    const double width = std::max(height, QFontMetrics(small).horizontalAdvance(words) + 6);
    const QRectF place(std::min(one.place.right() - width / 2, full_size().width() - width), std::max(0.0, one.place.top() - height / 2.0), width, height);
    painter.setPen(Qt::NoPen);
    const std::vector<QColor> starts = starts_at(one.number);
    painter.setBrush(starts.empty() ? palette().color(QPalette::Highlight) : starts.front());
    painter.drawRoundedRect(place, height / 2.0, height / 2.0);
    painter.setPen(starts.empty() ? palette().color(QPalette::HighlightedText) : GROUND);
    painter.setFont(small);
    painter.drawText(place, Qt::AlignCenter, words);
    painter.setFont(font());
}

std::vector<arrow_label> zone_map::route_labels() const {
    std::vector<const map_route*> shown;
    for (std::size_t number = 0; number < routes.size(); number++) {
        if (!hidden_routes.contains(number)) {
            shown.push_back(&routes[number]);
        }
    }
    std::vector<QRectF> icons;
    std::vector<QRectF> signs = nests | std::views::values | std::ranges::to<std::vector>();
    for (const placed_mark& one : placed) {
        (starts_at(one.number).empty() ? icons : signs).push_back(one.place);
    }
    return route_drawing::labels(shown, icons, signs, zoom, font());
}

void zone_map::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(GROUND);
    painter.drawRoundedRect(rect(), CORNER, CORNER);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, zoom < 2);
    painter.translate(-offset);
    painter.drawImage(QRectF(QPointF(), full_size()), picture);
    QRectF name_place;
    if (!secret.isEmpty()) {
        painter.setPen(QPen(SECRET, 1, Qt::DashLine));
        painter.setBrush(Qt::NoBrush);
        const QRectF all = QRectF(secret.topLeft() * zoom, secret.size() * zoom).adjusted(-SECRET_ROOM, -SECRET_ROOM, SECRET_ROOM, SECRET_ROOM);
        const QRectF place = all.intersected(QRectF(QPointF(), full_size()).adjusted(1, 1, -1, -1));
        painter.drawRoundedRect(place, CORNER, CORNER);
        // above the frame unless the picture ends there
        const QString words = qtTrId("zone.secret");
        const QSizeF size(fontMetrics().horizontalAdvance(words) + 8, fontMetrics().height());
        name_place = QRectF(QPointF(std::min(place.left(), full_size().width() - size.width()), place.top() > size.height() ? place.top() - size.height() : place.bottom()), size);
    }
    for (std::size_t number = 0; number < routes.size(); number++) {
        if (!hidden_routes.contains(number)) {
            route_drawing::draw(painter, routes[number], zoom);
        }
    }
    // the sought ones are first and drawn over the others
    for (const placed_mark& one : placed | std::views::reverse) {
        painter.setOpacity(sought.empty() || number_of(one.number) ? 1 : PALE);
        draw_mark(painter, one);
    }
    painter.setOpacity(1);
    for (const auto& [number, place] : nests) {
        route_drawing::draw_nest(painter, place, routes[number].colour, nest.pixmap(QSize(nest_size(), nest_size()), devicePixelRatioF()));
    }
    route_arrow::draw_labels(painter, route_labels(), font());
    for (const placed_mark& one : placed) {
        if (const std::optional<int> number = number_of(one.number)) {
            draw_number(painter, one, *number);
        }
    }
    // over the icons that crowd it
    if (!name_place.isEmpty()) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(GROUND);
        painter.drawRoundedRect(name_place, 3, 3);
        painter.setPen(SECRET);
        painter.drawText(name_place, Qt::AlignCenter, qtTrId("zone.secret"));
    }
}

void zone_map::mouseMoveEvent(QMouseEvent* event) {
    const bool larger = full_size().width() > width() || full_size().height() > height();
    if (pressed && larger && (dragged || (event->position() - *pressed).manhattanLength() >= QApplication::startDragDistance())) {
        dragged = true;
        setCursor(Qt::ClosedHandCursor);
        move_to(offset_at_press - (event->position() - *pressed));
        return;
    }
    const placed_mark* under = mark_at(event->position());
    setCursor(under != nullptr && marks[under->number].layer != map_layer::veggie_elder ? Qt::PointingHandCursor : larger ? Qt::OpenHandCursor : Qt::ArrowCursor);
}

void zone_map::mousePressEvent(QMouseEvent* event) {
    event->setAccepted(event->button() == Qt::LeftButton);
    if (event->button() == Qt::LeftButton) {
        pressed = event->position();
        offset_at_press = offset;
        dragged = false;
    }
}

void zone_map::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) {
        return;
    }
    pressed.reset();
    const placed_mark* under = mark_at(event->position());
    if (std::exchange(dragged, false)) {
        setCursor(Qt::OpenHandCursor);
        return;
    }
    if (under == nullptr) {
        return;
    }
    // the map goes with the panel a monster opens
    const map_layer layer = marks[under->number].layer;
    const int id = marks[under->number].id;
    if (layer == map_layer::gathering) {
        Q_EMIT point_clicked(id);
    }
    else if (layer != map_layer::veggie_elder) {
        Q_EMIT creature_clicked(id);
    }
}

void zone_map::wheelEvent(QWheelEvent* event) {
    if (!event->modifiers().testFlag(Qt::ControlModifier)) {
        event->ignore();
        return;
    }
    turned += event->angleDelta().y();
    for (; std::abs(turned) >= WHEEL_STEP; turned -= turned > 0 ? WHEEL_STEP : -WHEEL_STEP) {
        step_zoom(turned > 0, event->position());
    }
    event->accept();
}
