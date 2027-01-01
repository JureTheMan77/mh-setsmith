#include "route_arrow.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>

#include <QFontMetricsF>
#include <QPainterPath>

#include "source_words.h"

namespace {
    constexpr QColor SHADOW(0, 0, 0, 150);
    constexpr QColor LABEL_GROUND(20, 22, 26, 225);
    constexpr QColor LABEL_TEXT(240, 240, 240);

    constexpr double THIN = 1.5;
    constexpr double THICK = 4;
    constexpr double FAINT = 0.45;
    constexpr double HEAD = 7; // of the thinnest arrow
    constexpr double HEAD_STEP = 1.5;
    constexpr double NEAREST_HEAD = 0.2; // of the way, a head nearer to the beginning looks like one of another arrow
    constexpr int PARTS = 24; // of a curve
    constexpr double LABEL_SIDE = 3;
    constexpr double LABEL_SMALLER = 0.85; // than the text around it
    constexpr double ALL = 0.9995; // what rounds to everything is the only way
    constexpr std::array LABEL_PARTS{0.5, 0.46, 0.54, 0.42, 0.58, 0.38, 0.62, 0.34, 0.66, 0.3, 0.7, 0.26, 0.74};
    constexpr double LESS = 0.001; // a picture under a label or a head is better than another one of them
    constexpr int MOST_ROUNDS = 8; // of moving the labels

    double covered_by(const QPolygonF& head, const std::vector<QPolygonF>& others) {
        return std::ranges::fold_left(others, 0.0, [&head](const double sum, const QPolygonF& other) {
            const QRectF both = head.boundingRect().intersected(other.boundingRect());
            // the corners of the two boxes may be empty
            return sum + (!both.isEmpty() && head.intersects(other) ? both.width() * both.height() : 0);
        });
    }

    double covered_by(const QRectF& place, const std::vector<QRectF>& others) {
        return std::ranges::fold_left(others, 0.0, [&place](const double sum, const QRectF& other) {
            const QRectF both = place.intersected(other);
            return sum + both.width() * both.height();
        });
    }
}

route_arrow::route_arrow(const QPointF& from, const QPointF& to, const double room_at_start, const double room_at_end, const double bend) : from(from), to(to) {
    const QPointF way = to - from;
    const double length = std::hypot(way.x(), way.y());
    bent = (from + to) / 2 + QPointF(-way.y(), way.x()) * bend;
    first = length > 0 ? room_at_start / length : 1;
    last = length > 0 ? 1 - room_at_end / length : 0;
}

QPointF route_arrow::at(const double part) const {
    return from * (1 - part) * (1 - part) + bent * 2 * part * (1 - part) + to * part * part;
}

double route_arrow::length() const {
    return std::hypot(to.x() - from.x(), to.y() - from.y());
}

void route_arrow::draw_to(QPainter& painter, const QColor& colour, const double weight, const double end) const {
    const double width = std::lerp(THIN, THICK, weight);
    QPainterPath line(at(first));
    for (int part = 1; part <= PARTS; part++) {
        line.lineTo(at(std::lerp(first, end, part / static_cast<double>(PARTS))));
    }
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(SHADOW, width + 2, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin));
    painter.drawPath(line);
    painter.setPen(QPen(colour, width, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin));
    painter.drawPath(line);
}

void route_arrow::draw_line(QPainter& painter, const QColor& colour, const double weight) const {
    painter.setOpacity(std::lerp(FAINT, 1.0, weight));
    draw_to(painter, colour, weight, last);
    painter.setOpacity(1);
}

QPolygonF route_arrow::head_at(const double part, const double weight) const {
    const double head = HEAD + std::lerp(THIN, THICK, weight);
    const QPointF tip = at(part);
    const QPointF along = tip - at(std::max(first, part - head / length()));
    const double angle = std::atan2(along.y(), along.x());
    QPolygonF out{tip};
    for (const double side : {-1.0, 1.0}) {
        const double back = angle + std::numbers::pi - side * 0.5;
        out << tip + QPointF(std::cos(back), std::sin(back)) * head;
    }
    return out;
}

void route_arrow::draw_head(QPainter& painter, const QPolygonF& head, const QColor& colour) {
    painter.setBrush(colour);
    painter.setPen(QPen(SHADOW, 1));
    painter.drawPolygon(head);
}

void route_arrow::draw(QPainter& painter, const QColor& colour, const double weight) const {
    painter.setOpacity(std::lerp(FAINT, 1.0, weight));
    // the line ends inside of the head
    draw_to(painter, colour, weight, std::max(first, last - 0.6 * (HEAD + std::lerp(THIN, THICK, weight)) / length()));
    draw_head(painter, head_at(last, weight), colour);
    painter.setOpacity(1);
}

QPolygonF route_arrow::free_head(const double weight, const std::vector<QPolygonF>& heads, const std::vector<QPolygonF>& signs) const {
    QPolygonF best;
    double least = std::numeric_limits<double>::max();
    for (double part = last; part >= std::lerp(first, last, NEAREST_HEAD); part -= HEAD_STEP / length()) {
        const QPolygonF head = head_at(part, weight);
        const double covered = covered_by(head, heads) + LESS * covered_by(head, signs);
        if (covered < least) {
            least = covered;
            best = head;
        }
        if (covered <= 0) {
            break;
        }
    }
    return best;
}

QRectF route_arrow::label_place(const QSizeF& size, const std::vector<QRectF>& others, const std::vector<QRectF>& pictures) const {
    QRectF best;
    double least = std::numeric_limits<double>::max();
    for (const double part : LABEL_PARTS) {
        const QPointF middle = at(std::lerp(first, last, part));
        const QRectF place(middle - QPointF(size.width(), size.height()) / 2, size);
        const double covered = covered_by(place, others) + LESS * covered_by(place, pictures);
        if (covered < least) {
            least = covered;
            best = place;
        }
    }
    return best;
}

std::vector<QRectF> route_arrow::label_places(const std::vector<route_arrow>& arrows, const std::vector<QSizeF>& sizes, const std::vector<QRectF>& fixed, const std::vector<QRectF>& pictures) {
    std::vector<QRectF> out;
    std::vector<QRectF> others = fixed;
    for (std::size_t number = 0; number < arrows.size(); number++) {
        out.push_back(arrows[number].label_place(sizes[number], others, pictures));
        others.push_back(out.back());
    }
    // the first ones did not know where the later ones would be
    bool moved = true;
    for (int round = 0; moved && round < MOST_ROUNDS; round++) {
        moved = false;
        for (std::size_t number = 0; number < arrows.size(); number++) {
            others = fixed;
            for (std::size_t other = 0; other < out.size(); other++) {
                if (other != number) {
                    others.push_back(out[other]);
                }
            }
            const QRectF place = arrows[number].label_place(sizes[number], others, pictures);
            moved = moved || place != out[number];
            out[number] = place;
        }
    }
    return out;
}

QString route_arrow::chance_text(const double chance) {
    return chance >= ALL ? QString() : source_words::chance(std::clamp(static_cast<int>(std::lround(chance * 100)), 1, 99));
}

QFont route_arrow::label_font(const QFont& of) {
    QFont out = of;
    if (of.pixelSize() > 0) {
        out.setPixelSize(static_cast<int>(std::lround(of.pixelSize() * LABEL_SMALLER)));
    }
    else {
        out.setPointSizeF(of.pointSizeF() * LABEL_SMALLER);
    }
    return out;
}

QSizeF route_arrow::label_size(const QString& text, const QFont& of) {
    const QFontMetricsF metrics(label_font(of));
    return {metrics.horizontalAdvance(text) + 2 * LABEL_SIDE, metrics.height()};
}

void route_arrow::draw_labels(QPainter& painter, const std::vector<arrow_label>& labels, const QFont& of) {
    painter.setFont(label_font(of));
    for (const arrow_label& one : labels) {
        painter.setPen(QPen(one.colour, 1));
        painter.setBrush(LABEL_GROUND);
        painter.drawRoundedRect(one.place, LABEL_SIDE, LABEL_SIDE);
        painter.setPen(LABEL_TEXT);
        painter.drawText(one.place, Qt::AlignCenter, one.text);
    }
    painter.setFont(of);
}
