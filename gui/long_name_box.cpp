#include "long_name_box.h"

#include <algorithm>

#include <QAbstractItemView>
#include <QStyle>

void long_name_box::showPopup() {
    // the list has its font and style only now
    view()->ensurePolished();
    int longest = 0;
    for (int index = 0; index < count(); index++) {
        // sizeHintForColumn leaves out some of the rows
        longest = std::max(longest, view()->sizeHintForIndex(model()->index(index, modelColumn(), rootModelIndex())).width());
    }
    // the window around the list, the list alone would be cut off
    QWidget* window = view()->parentWidget();
    const QMargins edge = window->contentsMargins();
    window->setMinimumWidth(longest + edge.left() + edge.right() + 2 * view()->frameWidth() + view()->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, view()));
    QComboBox::showPopup();
}
