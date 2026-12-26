#include "tip_button.h"

#include <QApplication>
#include <QPainter>
#include <QPainterPath>

#include "card_colours.h"

namespace {
    constexpr int SIZE = 24;
}

tip_button::tip_button(const mark kind, QWidget* parent) : QAbstractButton(parent), kind(kind) {
    setFocusPolicy(Qt::NoFocus);
    setFixedSize(SIZE, SIZE);
    setAttribute(Qt::WA_Hover);
}

QSize tip_button::sizeHint() const {
    return {SIZE, SIZE};
}

void tip_button::paintEvent(QPaintEvent*) {
    const QPalette palette = QApplication::palette();
    const QColor window = palette.color(QPalette::Window);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    if (underMouse()) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(blended(window, palette.color(QPalette::WindowText), isDown() ? 0.25 : 0.13));
        painter.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 4, 4);
    }
    const QColor colour = underMouse() ? palette.color(QPalette::WindowText) : muted_colour(palette);
    painter.setPen(QPen(colour, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.translate(width() / 2.0, height() / 2.0);
    if (kind == mark::close) {
        painter.drawLine(QPointF(-4, -4), QPointF(4, 4));
        painter.drawLine(QPointF(4, -4), QPointF(-4, 4));
        return;
    }
    // a tack that leans to the right
    painter.rotate(40);
    painter.setBrush(colour);
    QPainterPath head;
    head.moveTo(-3, -7);
    head.lineTo(3, -7);
    head.lineTo(2, -5);
    head.lineTo(2, -1);
    head.lineTo(4.5, 1.5);
    head.lineTo(-4.5, 1.5);
    head.lineTo(-2, -1);
    head.lineTo(-2, -5);
    head.closeSubpath();
    painter.drawPath(head);
    painter.drawLine(QPointF(0, 1.5), QPointF(0, 7.5));
}
