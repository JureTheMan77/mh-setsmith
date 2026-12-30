//
// A row of the reference list: icon and name with a quiet note on the right, a heading in bold
//

#ifndef SETSMITH_REFERENCE_ROW_DELEGATE_H
#define SETSMITH_REFERENCE_ROW_DELEGATE_H

#include <QStyledItemDelegate>

class reference_row_delegate : public QStyledItemDelegate {
    Q_OBJECT

protected:
    // the name ends before the note
    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override;

public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    [[nodiscard]] QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
};

#endif //SETSMITH_REFERENCE_ROW_DELEGATE_H
