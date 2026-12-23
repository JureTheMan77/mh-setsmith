#ifndef SETSMITH_BRANCH_DELEGATE_H
#define SETSMITH_BRANCH_DELEGATE_H

#include <QStyledItemDelegate>

// a branch row of the Extra Skills list: the first extra_row::BOLD_ROLE characters are bold, a row without the role is drawn as usual
class branch_delegate : public QStyledItemDelegate {
    Q_OBJECT

public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
};

#endif //SETSMITH_BRANCH_DELEGATE_H
