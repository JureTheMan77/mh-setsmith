#include "bowgun_panel.h"

#include <algorithm>

#include <QApplication>
#include <QMouseEvent>
#include <QWheelEvent>

#include "floating_ground.h"

bowgun_panel::bowgun_panel(QWidget* parent) : QFrame(parent) {
    setFrameShape(QFrame::StyledPanel);
    // a click on the ground would else give the focus to the list
    setFocusPolicy(Qt::ClickFocus);
    qApp->installEventFilter(this);
    connect(qApp, &QApplication::focusChanged, this, [this](const QWidget* before, const QWidget* now) {
        // no focus at all is another window in front
        if (before != nullptr && isAncestorOf(before) && now != nullptr && now != this && !isAncestorOf(now)) {
            leave();
        }
    });
}

void bowgun_panel::leave() {
    if (!gone) {
        gone = true;
        Q_EMIT left();
    }
}

bool bowgun_panel::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::Wheel) {
        const auto* under = qobject_cast<const QWidget*>(watched);
        if (under != nullptr && under != this && !isAncestorOf(under)) {
            leave();
        }
    }
    return QFrame::eventFilter(watched, event);
}

void bowgun_panel::paintEvent(QPaintEvent*) {
    paint_floating_ground(*this);
}

void bowgun_panel::mousePressEvent(QMouseEvent* event) {
    event->accept();
}

void bowgun_panel::mouseDoubleClickEvent(QMouseEvent* event) {
    event->accept();
}

void bowgun_panel::wheelEvent(QWheelEvent* event) {
    event->accept();
}

void bowgun_panel::place_beside(const QRect& row) {
    const QRect area = parentWidget()->rect();
    QRect place(row.bottomLeft() + QPoint(0, 1), sizeHint());
    if (place.bottom() > area.bottom() && row.top() - place.height() >= area.top()) {
        place.moveBottom(row.top() - 1);
    }
    place.moveRight(std::min(place.right(), area.right()));
    place.moveLeft(std::max(place.left(), area.left()));
    place.moveBottom(std::min(place.bottom(), area.bottom()));
    place.moveTop(std::max(place.top(), area.top()));
    setGeometry(place);
}
