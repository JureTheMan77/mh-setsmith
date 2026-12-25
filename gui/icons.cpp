#include "icons.h"

#include <functional>

#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

namespace {
    constexpr int SIZE = 20;

    // the drawing works on 20 × 20 and is done once more at twice the size for sharp screens
    QIcon draw_icon(const std::function_ref<void(QPainter&)> draw) {
        QIcon icon;
        for (const int scale : {1, 2}) {
            QPixmap pixmap(SIZE * scale, SIZE * scale);
            pixmap.fill(Qt::transparent);
            QPainter painter(&pixmap);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.scale(scale, scale);
            draw(painter);
            painter.end();
            icon.addPixmap(pixmap);
        }
        return icon;
    }

    void fill(QPainter& painter, const QPainterPath& path, const QColor& color) {
        painter.setPen(QPen(color.darker(170), 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(color);
        painter.drawPath(path);
    }

    QPainterPath polygon(std::initializer_list<QPointF> points) {
        QPainterPath path;
        path.addPolygon(QPolygonF(points));
        path.closeSubpath();
        return path;
    }

    QPainterPath flame() {
        QPainterPath path;
        path.moveTo(10, 2);
        path.cubicTo(13, 7, 17, 9, 15, 14);
        path.cubicTo(14, 18, 6, 18, 5, 14);
        path.cubicTo(4, 10, 8, 9, 7, 5);
        path.cubicTo(9, 7, 10, 5, 10, 2);
        path.closeSubpath();
        return path;
    }

    QPainterPath drop() {
        QPainterPath path;
        path.moveTo(10, 2);
        path.cubicTo(13, 7, 16, 10, 16, 13);
        path.cubicTo(16, 19, 4, 19, 4, 13);
        path.cubicTo(4, 10, 7, 7, 10, 2);
        path.closeSubpath();
        return path;
    }

    QPainterPath bolt() {
        return polygon({{12, 1}, {4, 11}, {9, 11}, {7, 19}, {16, 8}, {11, 8}});
    }

    void snowflake(QPainter& painter, const QColor& color) {
        painter.setPen(QPen(color, 2, Qt::SolidLine, Qt::RoundCap));
        painter.translate(10, 10);
        for (int arm = 0; arm < 3; arm++) {
            painter.drawLine(QPointF(0, -8), QPointF(0, 8));
            painter.drawLine(QPointF(0, -5), QPointF(-2.5, -7.5));
            painter.drawLine(QPointF(0, -5), QPointF(2.5, -7.5));
            painter.drawLine(QPointF(0, 5), QPointF(-2.5, 7.5));
            painter.drawLine(QPointF(0, 5), QPointF(2.5, 7.5));
            painter.rotate(60);
        }
    }

    void claws(QPainter& painter, const QColor& color) {
        painter.setPen(QPen(color, 2.4, Qt::SolidLine, Qt::RoundCap));
        painter.setBrush(Qt::NoBrush);
        for (const qreal x : {4.0, 9.0, 14.0}) {
            QPainterPath path;
            path.moveTo(x, 17);
            path.cubicTo(x + 3, 12, x + 3, 6, x + 1, 2);
            painter.drawPath(path);
        }
    }
}

QColor element_color(const element kind) {
    switch (kind) {
    case element::fire:
        return {230, 80, 40};
    case element::water:
        return {50, 120, 230};
    case element::thunder:
        return {235, 190, 20};
    case element::ice:
        return {110, 200, 235};
    case element::dragon:
        return {150, 70, 200};
    }
    return {128, 128, 128};
}

QIcon element_icon(const element kind) {
    const QColor color = element_color(kind);
    return draw_icon([&](QPainter& painter) {
        switch (kind) {
        case element::fire:
            fill(painter, flame(), color);
            break;
        case element::water:
            fill(painter, drop(), color);
            break;
        case element::thunder:
            fill(painter, bolt(), color);
            break;
        case element::ice:
            snowflake(painter, color);
            break;
        case element::dragon:
            claws(painter, color);
            break;
        }
    });
}

QIcon attribute_icon(const user_data::weapon_attribute kind, const game_icons& icons) {
    using user_data::weapon_attribute;
    switch (kind) {
    case weapon_attribute::fire:
        return element_icon(element::fire);
    case weapon_attribute::water:
        return element_icon(element::water);
    case weapon_attribute::thunder:
        return element_icon(element::thunder);
    case weapon_attribute::dragon:
        return element_icon(element::dragon);
    case weapon_attribute::ice:
        return element_icon(element::ice);
    case weapon_attribute::poison:
        return icons.status("poison");
    case weapon_attribute::paralysis:
        return icons.status("paralysis");
    case weapon_attribute::sleep:
        return icons.status("sleep");
    }
    return {};
}
