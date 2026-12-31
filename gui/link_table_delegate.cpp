#include "link_table_delegate.h"

#include <QApplication>
#include <QHeaderView>
#include <QPainter>

#include "card_colours.h"
#include "link_table.h"

namespace {
    // a magnifier, filled for what is looked for
    void draw_sign(QPainter& painter, const QRectF& place, const QColor& colour, const bool sought) {
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(colour, 1.6, Qt::SolidLine, Qt::RoundCap));
        painter.setBrush(sought ? QBrush(colour) : QBrush(Qt::NoBrush));
        const QRectF glass(place.left() + 1, place.top() + 1, place.width() * 0.62, place.height() * 0.62);
        painter.drawEllipse(glass);
        const double edge = glass.width() / 2 * 0.71;
        painter.drawLine(glass.center() + QPointF(edge, edge), place.bottomRight());
    }
}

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
                if (const QRect sign = table->sign_place(index); !sign.isEmpty()) {
                    const bool sought = table->is_sought(*cell->get_subject());
                    draw_sign(*painter, sign, sought || table->get_rows().get_told_sign() == index ? palette.color(QPalette::Highlight) : muted_colour(palette), sought);
                    painter->setRenderHint(QPainter::Antialiasing, false);
                    place.setRight(sign.left() - link_table::SIGN_GAP);
                }
                if (const std::vector<QRect> more = table->more_places(index); !more.empty()) {
                    const std::vector<thing_look>& looks = table->get_rows().more_looks_at(*cell->get_subject());
                    for (std::size_t number = 0; number < more.size(); number++) {
                        painter->drawPixmap(more[number].topLeft(), looks[number].draw(link_table::ICON_SIZE, table->devicePixelRatioF()));
                    }
                    place.setRight(more.front().left() - link_table::ICON_GAP);
                }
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
