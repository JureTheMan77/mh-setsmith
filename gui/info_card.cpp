#include "info_card.h"

#include <QPainter>
#include <QVBoxLayout>

#include "card_colours.h"

namespace {
    constexpr int CORNER = 6;
    constexpr int MARGIN = 10;
    constexpr int GAP = 4;
}

info_card::info_card(QWidget* parent) : QWidget(parent), body(new QVBoxLayout(this)) {
    body->setContentsMargins(MARGIN, MARGIN, MARGIN, MARGIN);
    body->setSpacing(GAP);
}

void info_card::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QColor ground = palette().color(QPalette::Window);
    const QColor text = palette().color(QPalette::WindowText);
    painter.setPen(blended(ground, text, CARD_HOVER_TINT));
    painter.setBrush(blended(ground, text, CARD_TINT));
    painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), CORNER, CORNER);
}
