#include "zone_map.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>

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

    int icon_size(const map_layer layer) {
        return layer == map_layer::gathering ? POINT_ICON : CREATURE_ICON;
    }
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

void zone_map::place_marks() {
    placed.clear();
    std::vector<QRectF> wanted;
    for (std::size_t number = 0; number < marks.size(); number++) {
        const map_mark& one = marks[number];
        if (!layers.contains(one.layer)) {
            continue;
        }
        const double size = icon_size(one.layer) + 2 * EDGE;
        const QPointF centre = one.spot * zoom;
        // whole pixels keep the icons sharp
        wanted.emplace_back(QPointF((centre - QPointF(size / 2, size / 2)).toPoint()), QSizeF(size, size));
        placed.push_back({number, {}});
    }
    const std::vector<QRectF> places = spread(std::move(wanted), QRectF(QPointF(), QSizeF(sizeHint())));
    for (std::size_t number = 0; number < placed.size(); number++) {
        placed[number].place = places[number];
    }
    update();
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

bool zone_map::event(QEvent* event) {
    if (event->type() == QEvent::ToolTip) {
        const auto* help = static_cast<QHelpEvent*>(event);
        if (const placed_mark* under = mark_at(help->pos())) {
            QToolTip::showText(help->globalPos(), marks[under->number].tip, this, under->place.toRect());
        }
        else {
            QToolTip::hideText();
        }
        return true;
    }
    return QWidget::event(event);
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
    const QColor text = palette().color(QPalette::WindowText);
    QColor ground = palette().color(QPalette::Base);
    ground.setAlphaF(0.85F);
    for (const placed_mark& one : placed) {
        const map_mark& mark = marks[one.number];
        const bool is_chosen = mark.layer == map_layer::gathering && mark.id == chosen;
        painter.setBrush(ground);
        painter.setPen(is_chosen ? QPen(highlight_colour(palette()), 2) : QPen(blended(ground, text, 0.4)));
        painter.drawRoundedRect(one.place.adjusted(0.5, 0.5, -0.5, -0.5), 3, 3);
        painter.drawPixmap(one.place.topLeft() + QPointF(EDGE, EDGE), mark.look.draw(icon_size(mark.layer), devicePixelRatioF()));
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
    setCursor(mark_at(event->position()) != nullptr ? Qt::PointingHandCursor : Qt::ArrowCursor);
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
    else {
        Q_EMIT creature_clicked(id);
    }
}
