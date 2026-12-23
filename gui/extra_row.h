//
// A row of the Extra skills list: a cell with a sort key sorts by it instead of its text, branch rows keep their order
//

#ifndef SETSMITH_EXTRA_ROW_H
#define SETSMITH_EXTRA_ROW_H

#include <QTreeWidgetItem>

class extra_row : public QTreeWidgetItem {
public:
    // the role of the sort key, Qt::UserRole holds the combination
    static constexpr int SORT_ROLE = Qt::UserRole + 1;
    // the index of a branch row, branches keep this order in both directions
    static constexpr int BRANCH_ROLE = Qt::UserRole + 2;
    // how many characters at the start of a branch row are bold
    static constexpr int BOLD_ROLE = Qt::UserRole + 3;

    using QTreeWidgetItem::QTreeWidgetItem;

    [[nodiscard]] bool operator<(const QTreeWidgetItem& other) const override;
};

#endif //SETSMITH_EXTRA_ROW_H
