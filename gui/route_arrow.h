//
// An arrow between two places, bent so that there and back do not cover each other
//

#ifndef SETSMITH_ROUTE_ARROW_H
#define SETSMITH_ROUTE_ARROW_H

#include <vector>

#include <QColor>
#include <QFont>
#include <QPainter>
#include <QPointF>
#include <QString>

// words in a box on an arrow
struct arrow_label {
    QRectF place;
    QString text;
    QColor colour; // of its frame
};

class route_arrow {
private:
    QPointF from;
    QPointF bent;
    QPointF to;
    double first; // the parts of the curve where it begins and ends
    double last;

    [[nodiscard]] QRectF label_place(const QSizeF& size, const std::vector<QRectF>& others) const;

public:
    static constexpr double BEND = 0.18; // of the length

    // the rooms stay free around the two places, a bend of 0 is a straight arrow
    route_arrow(const QPointF& from, const QPointF& to, double room_at_start, double room_at_end, double bend = BEND);

    [[nodiscard]] QPointF at(double part) const;

    // false when the two places are too near each other
    [[nodiscard]] bool has_room() const {
        return first < last;
    }

    // a weight of 1 is the thickest
    void draw(QPainter& painter, const QColor& colour, double weight) const;

    // Near the middle of its arrow each, where the labels cover the least of each other and of the boxes that stay.
    [[nodiscard]] static std::vector<QRectF> label_places(const std::vector<route_arrow>& arrows, const std::vector<QSizeF>& sizes, const std::vector<QRectF>& fixed);

    // "75%", nothing for the only way
    [[nodiscard]] static QString chance_text(double chance);
    [[nodiscard]] static QFont label_font(const QFont& of);
    [[nodiscard]] static QSizeF label_size(const QString& text, const QFont& of);
    static void draw_labels(QPainter& painter, const std::vector<arrow_label>& labels, const QFont& of);
};

#endif //SETSMITH_ROUTE_ARROW_H
