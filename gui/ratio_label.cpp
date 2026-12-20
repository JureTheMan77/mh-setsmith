#include "ratio_label.h"

#include <utility>

#include <QEvent>

ratio_label::ratio_label(std::function<QPixmap(qreal)> draw, const int size, QWidget* parent) : QLabel(parent), draw(std::move(draw)) {
    setFixedSize(size, size);
    setPixmap(this->draw(devicePixelRatioF()));
}

bool ratio_label::event(QEvent* event) {
    if (event->type() == QEvent::DevicePixelRatioChange) {
        setPixmap(draw(devicePixelRatioF()));
    }
    return QLabel::event(event);
}

void ratio_label::refresh_colours() {
    setPixmap(draw(devicePixelRatioF()));
}
