#include "reference_link.h"

#include <QApplication>
#include <QEvent>
#include <QMouseEvent>
#include <QPainter>

#include "card_colours.h"
#include "reference_thing.h"

namespace {
    constexpr int GAP = 5;
}

reference_link::reference_link(const reference_data& data, const user_data::reference_subject& subject, QWidget* parent)
    : QWidget(parent), subject(subject), look(data.get_game(), data.get_icons(), thing_of(subject)) {
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    show_gear(this, thing_of(subject));
    refresh_colours();
}

QSize reference_link::sizeHint() const {
    return {ICON_SIZE + GAP + fontMetrics().horizontalAdvance(look.get_name()), std::max(ICON_SIZE, fontMetrics().height())};
}

QSize reference_link::minimumSizeHint() const {
    return sizeHint();
}

void reference_link::refresh_colours() {
    QPalette own = palette();
    own.setColor(QPalette::WindowText, link_colour(QApplication::palette(), surface::window));
    setPalette(own);
}

void reference_link::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.drawPixmap(0, (height() - ICON_SIZE) / 2, look.draw(ICON_SIZE, devicePixelRatioF()));
    QFont shown = font();
    shown.setUnderline(underMouse());
    painter.setFont(shown);
    painter.setPen(palette().color(QPalette::WindowText));
    painter.drawText(rect().adjusted(ICON_SIZE + GAP, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, look.get_name());
}

void reference_link::enterEvent(QEnterEvent* event) {
    update();
    QWidget::enterEvent(event);
}

void reference_link::leaveEvent(QEvent* event) {
    update();
    QWidget::leaveEvent(event);
}

void reference_link::mousePressEvent(QMouseEvent* event) {
    event->setAccepted(event->button() == Qt::LeftButton);
}

void reference_link::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint())) {
        Q_EMIT clicked(subject);
    }
}
