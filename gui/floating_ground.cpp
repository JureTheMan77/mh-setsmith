#include "floating_ground.h"

#include <QApplication>
#include <QPainter>
#include <QWidget>

#include "card_colours.h"

namespace {
    constexpr qreal RADIUS = 6;
}

void paint_floating_ground(QWidget& widget) {
    const QPalette palette = QApplication::palette();
    QPainter painter(&widget);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(line_colour(palette), 1));
    painter.setBrush(palette.color(QPalette::Window));
    painter.drawRoundedRect(QRectF(widget.rect()).adjusted(0.5, 0.5, -0.5, -0.5), RADIUS, RADIUS);
}
