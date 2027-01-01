//
// Draws the cells of a table in the reference: links in their colour, underlined under the mouse, headings in bold
//

#ifndef SETSMITH_LINK_TABLE_DELEGATE_H
#define SETSMITH_LINK_TABLE_DELEGATE_H

#include <QStyledItemDelegate>

class link_table;

class link_table_delegate : public QStyledItemDelegate {
    Q_OBJECT

private:
    const link_table* table;

    // of a cell in the head of a sorted table, as the lists of the window have it
    void draw_ground(QPainter* painter, const QRect& place, const QModelIndex& index) const;

public:
    // the table owns it
    explicit link_table_delegate(link_table* table);

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
};

#endif //SETSMITH_LINK_TABLE_DELEGATE_H
