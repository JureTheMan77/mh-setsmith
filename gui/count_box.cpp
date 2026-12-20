#include "count_box.h"

#include <QWheelEvent>

count_box::count_box(QWidget* parent) : QComboBox(parent) {
    // the wheel gives no focus
    setFocusPolicy(Qt::StrongFocus);
}

void count_box::wheelEvent(QWheelEvent* event) {
    if (!hasFocus()) {
        // the area around takes it
        event->ignore();
        return;
    }
    QComboBox::wheelEvent(event);
}
