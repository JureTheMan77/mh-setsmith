#ifndef SETSMITH_OWNED_DELEGATE_H
#define SETSMITH_OWNED_DELEGATE_H

#include <QStyledItemDelegate>

class QFontMetrics;

// a row of the owned page: mark, icon, name and the value on the right; double click or F2 edits the value,
// in the cell or for a bowgun in a panel beside the row
class owned_delegate : public QStyledItemDelegate {
    Q_OBJECT

private:
    // the width of a column of the list, nothing for the width of item_size
    int column_width = 0;
    // what the panel of a bowgun lies on, the list itself can be a row high
    QWidget* panel_area = nullptr;

public:
    explicit owned_delegate(QWidget* panel_area, QObject* parent = nullptr);

    void set_column_width(int width);

    // every row has this size, the columns follow it
    [[nodiscard]] static QSize item_size(const QFontMetrics& metrics);

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    [[nodiscard]] QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    [[nodiscard]] QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void setEditorData(QWidget* editor, const QModelIndex& index) const override;
    void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override;
    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
};

#endif //SETSMITH_OWNED_DELEGATE_H
