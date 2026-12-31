#include "link_table_delegate.h"

#include <QApplication>
#include <QHeaderView>
#include <QPainter>

#include "card_colours.h"
#include "link_table.h"

link_table_delegate::link_table_delegate(link_table* table) : QStyledItemDelegate(table), table(table) {
}

void link_table_delegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    const table_cell* cell = table->get_rows().cell_at(index);
    if (cell == nullptr) {
        return;
    }
    painter->save();
    // the table stands on the panel, a theme may have another palette for lists
    const QPalette palette = QApplication::palette();
    QRect place = option.rect;
    QFont font = table->font();
    QColor colour = palette.color(QPalette::WindowText);
    Qt::Alignment side = Qt::AlignLeft;
    if (table->get_rows().is_heading(index.row())) {
        font = table->heading_font();
        place.setTop(place.bottom() - table->verticalHeader()->defaultSectionSize());
    }
    else {
        place.setWidth(place.width() - table->get_gap());
        switch (cell->get_look()) {
            case table_cell::look::plain: break;
            case table_cell::look::quiet: colour = muted_colour(palette); break;
            case table_cell::look::number: side = Qt::AlignRight; break;
            case table_cell::look::head:
                side = Qt::AlignRight;
                colour = muted_colour(palette);
                break;
            case table_cell::look::icon:
                cell->get_mark().paint(painter, place, Qt::AlignRight | Qt::AlignVCenter);
                painter->restore();
                return;
            case table_cell::look::link:
                colour = link_colour(palette);
                font.setUnderline(table->is_hovered(index));
                if (!table->get_rows().has_icon(*cell)) {
                    break;
                }
                painter->drawPixmap(place.left(), place.top() + (place.height() - link_table::ICON_SIZE) / 2,
                                    table->get_rows().look_at(*cell->get_subject()).draw(link_table::ICON_SIZE, table->devicePixelRatioF()));
                place.setLeft(place.left() + link_table::ICON_SIZE + link_table::ICON_GAP);
                break;
        }
        if (!cell->get_mark().isNull()) {
            cell->get_mark().paint(painter, QRect(place.left(), place.top(), link_table::ICON_SIZE, place.height()));
            place.setLeft(place.left() + link_table::ICON_SIZE + link_table::ICON_GAP);
        }
    }
    painter->setFont(font);
    painter->setPen(colour);
    painter->drawText(place, side | Qt::AlignVCenter | Qt::TextSingleLine, QFontMetrics(font).elidedText(cell->get_text(), Qt::ElideRight, place.width()));
    painter->restore();
}
