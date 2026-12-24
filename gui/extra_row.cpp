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
    // a descending sort asks other < this, so the names turn with it and always go from A
    const bool ascending = treeWidget() == nullptr || treeWidget()->header()->sortIndicatorOrder() == Qt::AscendingOrder;
    const int names = QString::localeAwareCompare(text(0), other.text(0));
    return ascending ? names < 0 : names > 0;
}
