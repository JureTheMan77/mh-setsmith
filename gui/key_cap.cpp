#include "key_cap.h"

#include <utility>

#include <QApplication>
#include <QPainter>

#include "card_colours.h"

namespace {
    constexpr int BESIDE = 6;
    constexpr int ABOVE = 2;
}

key_cap::key_cap(QString name, QWidget* parent) : QWidget(parent), name(std::move(name)) {
    QFont small = font();
    small.setPointSizeF(small.pointSizeF() * 0.8);
    setFont(small);
    setFixedSize(sizeHint());
}

QSize key_cap::sizeHint() const {
    // the lower edge is thicker, as of a key
    return {fontMetrics().horizontalAdvance(name) + 2 * BESIDE, fontMetrics().height() + 2 * ABOVE + 1};
}

void key_cap::paintEvent(QPaintEvent*) {
    const QColor colour = muted_colour(QApplication::palette());
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(colour, 1));
    const QRectF top = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -1.5);
    painter.drawRoundedRect(top.translated(0, 1), 3, 3);
    painter.setBrush(QApplication::palette().color(QPalette::Window));
    painter.drawRoundedRect(top, 3, 3);
    painter.drawText(top, Qt::AlignCenter, name);
}
