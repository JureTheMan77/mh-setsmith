#include "zone_map.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <map>
#include <ranges>
#include <utility>

#include <QMouseEvent>
#include <QPainter>

#include "card_colours.h"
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
    constexpr double PALE = 0.3; // beside the sought ones
    constexpr int BADGE = 13;
}

zone_map::zone_map(const user_data::zone_picture& picture_arg, std::vector<map_mark> marks_arg, std::set<map_layer> layers_arg, QWidget* parent)
    : QWidget(parent), picture(QImage(reinterpret_cast<const uchar*>(picture_arg.get_pixels().data()), picture_arg.get_width(), picture_arg.get_height(), 4 * picture_arg.get_width(), QImage::Format_RGBA8888).copy()),
      marks(std::move(marks_arg)), layers(std::move(layers_arg)) {
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setFixedSize(sizeHint());
    place_marks();
}

QSize zone_map::sizeHint() const {
    return (QSizeF(picture.size()) * zoom).toSize();
}

void zone_map::fit(const int width) {
    const double all = std::max(LEAST_ZOOM, width / static_cast<double>(std::max(1, picture.width())));
    // a picture less than twice as large takes every pixel there is
    const double fitting = all < 2 ? all : std::min(std::floor(all), static_cast<double>(MOST_ZOOM));
    if (!qFuzzyCompare(fitting, zoom)) {
        zoom = fitting;
        setFixedSize(sizeHint());
        place_marks();
    }
}

std::optional<int> zone_map::number_of(const std::size_t mark) const {
    const auto found = std::ranges::find(sought, mark);
    return found != sought.end() ? std::optional(static_cast<int>(found - sought.begin()) + 1) : std::nullopt;
}

int zone_map::icon_size(const std::size_t mark) const {
    const bool of_monster = marks[mark].layer == map_layer::large_monsters || marks[mark].layer == map_layer::small_monsters;
    return of_monster || number_of(mark) ? CREATURE_ICON : POINT_ICON;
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
    const std::vector<QRectF> places = spread(std::move(wanted), QRectF(QPointF(), QSizeF(sizeHint())));
    for (std::size_t number = 0; number < placed.size(); number++) {
        placed[number].place = places[number];
    }
    update();
}

void zone_map::seek(std::vector<std::size_t> wanted) {
    sought = std::move(wanted);
    place_marks();
}

std::vector<QRectF> zone_map::sought_places() const {
    std::map<int, QRectF> out;
    for (const placed_mark& one : placed) {
        if (const std::optional<int> number = number_of(one.number)) {
            out.emplace(*number, one.place);
        }
    }
    const auto places = out | std::views::values;
    return {places.begin(), places.end()};
}

void zone_map::frame_secret(const QRectF& place) {
    secret = place;
    update();
}

void zone_map::show_layer(const map_layer which, const bool shown) {
    if (shown ? layers.insert(which).second : layers.erase(which) > 0) {
        place_marks();
    }
}

void zone_map::choose(const std::optional<int> point_id) {
    chosen = point_id;
    update();
}

std::optional<QRectF> zone_map::place_of(const map_layer layer, const int id) const {
    const auto found = std::ranges::find_if(placed, [&](const placed_mark& one) { return marks[one.number].layer == layer && marks[one.number].id == id; });
    return found != placed.end() ? std::optional(found->place) : std::nullopt;
}

const zone_map::placed_mark* zone_map::mark_at(const QPointF& at) const {
    const auto found = std::ranges::find_if(placed, [&at](const placed_mark& one) { return one.place.contains(at); });
    return found != placed.end() ? &*found : nullptr;
}

std::optional<std::pair<shown_sheet, QRect>> zone_map::sheet_at(const QPoint& at) const {
    const placed_mark* under = mark_at(at);
    return under != nullptr ? std::optional(std::pair(marks[under->number].told, under->place.toAlignedRect())) : std::nullopt;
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
    painter.drawPixmap(one.place.topLeft() + QPointF(EDGE, EDGE), mark.look.draw(icon_size(one.number), devicePixelRatioF()));
}

void zone_map::draw_number(QPainter& painter, const placed_mark& one, const int number) const {
    // in the corner, inside of the map
    const QString words = QString::number(number);
    QFont small = font();
    small.setPixelSize(BADGE - 3);
    small.setBold(true);
    const double width = std::max(BADGE, QFontMetrics(small).horizontalAdvance(words) + 6);
    const QRectF place(std::min(one.place.right() - width / 2, this->width() - width), std::max(0.0, one.place.top() - BADGE / 2.0), width, BADGE);
    painter.setPen(Qt::NoPen);
    painter.setBrush(palette().color(QPalette::Highlight));
    painter.drawRoundedRect(place, BADGE / 2.0, BADGE / 2.0);
    painter.setPen(palette().color(QPalette::HighlightedText));
    painter.setFont(small);
    painter.drawText(place, Qt::AlignCenter, words);
    painter.setFont(font());
}

void zone_map::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(GROUND);
    painter.drawRoundedRect(rect(), CORNER, CORNER);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, zoom < 2);
    painter.drawImage(rect(), picture);
    QRectF name_place;
    if (!secret.isEmpty()) {
        painter.setPen(QPen(SECRET, 1, Qt::DashLine));
        painter.setBrush(Qt::NoBrush);
        const QRectF all = QRectF(secret.topLeft() * zoom, secret.size() * zoom).adjusted(-SECRET_ROOM, -SECRET_ROOM, SECRET_ROOM, SECRET_ROOM);
        const QRectF place = all.intersected(QRectF(rect()).adjusted(1, 1, -1, -1));
        painter.drawRoundedRect(place, CORNER, CORNER);
        // above the frame unless the picture ends there
        const QString words = qtTrId("zone.secret");
        const QSizeF size(fontMetrics().horizontalAdvance(words) + 8, fontMetrics().height());
        name_place = QRectF(QPointF(std::min(place.left(), width() - size.width()), place.top() > size.height() ? place.top() - size.height() : place.bottom()), size);
    }
    // the sought ones are first and drawn over the others
    for (const placed_mark& one : placed | std::views::reverse) {
        painter.setOpacity(sought.empty() || number_of(one.number) ? 1 : PALE);
        draw_mark(painter, one);
    }
    painter.setOpacity(1);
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
    const placed_mark* under = mark_at(event->position());
    setCursor(under != nullptr && marks[under->number].layer != map_layer::veggie_elder ? Qt::PointingHandCursor : Qt::ArrowCursor);
}

void zone_map::mousePressEvent(QMouseEvent* event) {
    event->setAccepted(event->button() == Qt::LeftButton);
}

void zone_map::mouseReleaseEvent(QMouseEvent* event) {
    const placed_mark* under = mark_at(event->position());
    if (event->button() != Qt::LeftButton || under == nullptr) {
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
