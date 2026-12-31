//
// The list of the reference: a click on the heading of a group folds it
//

#ifndef SETSMITH_REFERENCE_LIST_VIEW_H
#define SETSMITH_REFERENCE_LIST_VIEW_H

#include <QItemSelectionModel>
#include <QTreeView>

class reference_list_view : public QTreeView {
    Q_OBJECT

protected:
    // a heading leaves the chosen row as it is
    [[nodiscard]] QItemSelectionModel::SelectionFlags selectionCommand(const QModelIndex& index, const QEvent* event) const override;
    // the ground of a heading is as wide as the list
    void drawRow(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;

public:
    explicit reference_list_view(QWidget* parent = nullptr);
};

#endif //SETSMITH_REFERENCE_LIST_VIEW_H
