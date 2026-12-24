//
// Sizes the rows of the Extra skills list without measuring their texts again: every row is as high as a button, also one without buttons.
// Mutes the texts of the cells that ask for it.
//

#ifndef SETSMITH_EXTRA_ROW_DELEGATE_H
#define SETSMITH_EXTRA_ROW_DELEGATE_H

#include <QFont>
#include <QHash>
#include <QStyledItemDelegate>

// the list asks for the size of every cell on each layout, with thousands of rows the window would stand still
class extra_row_delegate : public QStyledItemDelegate {
    Q_OBJECT

private:
    int row_height;
    // the first column takes the room that is left, its width is never asked for
    mutable QHash<QString, int> widths;
    mutable QFont measured_font;

public:
    explicit extra_row_delegate(QObject* parent = nullptr);

    [[nodiscard]] QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;

protected:
    // the colour comes from the palette at each drawing, so it follows a change of it; a selected row keeps its own
    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override;
};

#endif //SETSMITH_EXTRA_ROW_DELEGATE_H
