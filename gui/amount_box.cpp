#include "amount_box.h"

#include <QWheelEvent>

amount_box::amount_box(QWidget* parent) : QSpinBox(parent) {
    // the wheel gives no focus
    setFocusPolicy(Qt::StrongFocus);
}

void amount_box::wheelEvent(QWheelEvent* event) {
    if (!hasFocus()) {
        // the list takes it
        event->ignore();
        return;
    }
    QSpinBox::wheelEvent(event);
}
