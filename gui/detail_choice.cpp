#include "detail_choice.h"

#include <QWheelEvent>

namespace {
    constexpr int LEAST_WIDTH = 120;
}

detail_choice::detail_choice(QWidget* parent) : long_name_box(parent) {
    // the wheel gives no focus
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
}

QSize detail_choice::minimumSizeHint() const {
    return long_name_box::minimumSizeHint().boundedTo({LEAST_WIDTH, QWIDGETSIZE_MAX});
}

void detail_choice::wheelEvent(QWheelEvent* event) {
    if (!hasFocus()) {
        // the panel takes it
        event->ignore();
        return;
    }
    long_name_box::wheelEvent(event);
}
