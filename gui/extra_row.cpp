#include "extra_row.h"

#include <QHeaderView>
#include <QTreeWidget>

bool extra_row::operator<(const QTreeWidgetItem& other) const {
    const int column = treeWidget() != nullptr ? treeWidget()->sortColumn() : 0;
    const QVariant mine = data(column, SORT_ROLE);
    const QVariant theirs = other.data(column, SORT_ROLE);
    if (!mine.isValid() || !theirs.isValid()) {
        return QTreeWidgetItem::operator<(other);
    }
    if (mine.toInt() != theirs.toInt()) {
        return mine.toInt() < theirs.toInt();
    }
    // a descending sort asks other < this, so the second key and the names turn with it and always go the same way
    const bool ascending = treeWidget() == nullptr || treeWidget()->header()->sortIndicatorOrder() == Qt::AscendingOrder;
    const int second = data(column, SECOND_ROLE).toInt() - other.data(column, SECOND_ROLE).toInt();
    if (second != 0) {
        return ascending ? second > 0 : second < 0;
    }
    const int names = QString::localeAwareCompare(text(0), other.text(0));
    return ascending ? names < 0 : names > 0;
}
