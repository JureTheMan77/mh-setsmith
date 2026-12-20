#include "extra_row.h"

#include <QHeaderView>
#include <QTreeWidget>

bool extra_row::operator<(const QTreeWidgetItem& other) const {
    const QVariant branch = data(0, BRANCH_ROLE);
    const QVariant other_branch = other.data(0, BRANCH_ROLE);
    if (branch.isValid() && other_branch.isValid()) {
        // a descending sort asks other < this, so the order turns with it
        const bool ascending = treeWidget() == nullptr || treeWidget()->header()->sortIndicatorOrder() == Qt::AscendingOrder;
        return ascending ? branch.toInt() < other_branch.toInt() : branch.toInt() > other_branch.toInt();
    }
    const int column = treeWidget() != nullptr ? treeWidget()->sortColumn() : 0;
    const QVariant mine = data(column, SORT_ROLE);
    const QVariant theirs = other.data(column, SORT_ROLE);
    if (mine.isValid() && theirs.isValid()) {
        return mine.toInt() < theirs.toInt();
    }
    return QTreeWidgetItem::operator<(other);
}
