//
// Draws the cells of a table in the reference: links in their colour, underlined under the mouse, headings in bold
//

#ifndef SETSMITH_LINK_TABLE_DELEGATE_H
#define SETSMITH_LINK_TABLE_DELEGATE_H

#include <QStyledItemDelegate>

#include "link_table_model.h"

class link_table;

class link_table_delegate : public QStyledItemDelegate {
    Q_OBJECT

private:
    const link_table* table;

public:
    // the part of it at a cell
    static void draw_line(QPainter* painter, const QRect& place, link_table_model::row_line line);

    // the table owns it
    explicit link_table_delegate(link_table* table);

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
};

#endif //SETSMITH_LINK_TABLE_DELEGATE_H
