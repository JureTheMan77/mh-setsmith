#include "reference_link.h"

#include <QApplication>
#include <QEvent>
#include <QMouseEvent>
#include <QPainter>

#include "card_colours.h"
#include "reference_thing.h"

namespace {
    constexpr int GAP = 5;
    // a name gives way down to this, the tip has it whole
    constexpr int LEAST_NAME = 50;
}

reference_link::reference_link(const reference_data& data, const user_data::reference_subject& subject, QWidget* parent)
    : QWidget(parent), subject(subject), look(look_of(data, subject)) {
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    if (const std::optional<shown_thing> thing = thing_of(subject)) {
        show_gear(this, *thing);
    }
    refresh_colours();
}

QSize reference_link::sizeHint() const {
    // the advance is rounded
    return {ICON_SIZE + GAP + fontMetrics().horizontalAdvance(look.get_name()) + 1, std::max(ICON_SIZE, fontMetrics().height())};
}

QSize reference_link::minimumSizeHint() const {
    return sizeHint().boundedTo({ICON_SIZE + GAP + LEAST_NAME, QWIDGETSIZE_MAX});
}

QRect reference_link::name_place() const {
    return rect().adjusted(ICON_SIZE + GAP, 0, 0, 0);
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
    const QRect place = name_place();
    painter.drawText(place, Qt::AlignLeft | Qt::AlignVCenter, fontMetrics().elidedText(look.get_name(), Qt::ElideRight, place.width()));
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
