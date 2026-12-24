//
// A row of the Extra skills list: a cell with a sort key sorts by it instead of its text, equal keys by the skills
//

#ifndef SETSMITH_EXTRA_ROW_H
#define SETSMITH_EXTRA_ROW_H

#include <QTreeWidgetItem>

class extra_row : public QTreeWidgetItem {
public:
    // the role of the sort key, Qt::UserRole holds the combination
    static constexpr int SORT_ROLE = Qt::UserRole + 1;
    // rows with equal sort keys go from the highest of these down, before the skills
    static constexpr int SECOND_ROLE = Qt::UserRole + 2;
    // whether the text of the cell is muted
    static constexpr int MUTED_ROLE = Qt::UserRole + 3;

    using QTreeWidgetItem::QTreeWidgetItem;

    [[nodiscard]] bool operator<(const QTreeWidgetItem& other) const override;
};

#endif //SETSMITH_EXTRA_ROW_H
