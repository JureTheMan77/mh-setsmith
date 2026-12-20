#include "fitted_scroll_area.h"

QSize fitted_scroll_area::sizeHint() const {
    const QSize base = QScrollArea::sizeHint();
    return widget() == nullptr ? base : QSize(widget()->width() + 2 * frameWidth(), base.height());
}
