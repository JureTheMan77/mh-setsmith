#include "link_table_delegate.h"

#include <QApplication>
#include <QHeaderView>
#include <QPainter>
#include <QStyleOptionHeader>

#include "card_colours.h"
#include "link_table.h"

namespace {
    constexpr int DIGIT = 9; // of the place of a column in the order
    constexpr int LARGE_DIGIT = 11;
    constexpr int LONE_SHIFT = 8; // the room of the digit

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

    // an arrow, the place of the column beside it when there are more, without the room for it over it
    void draw_order(QPainter& painter, const QRect& place, const QColor& colour, const std::pair<int, bool>& order, const bool numbered, const bool large) {
        const double wide = large ? 8 : link_table::ORDER_SIZE;
        const double high = large ? 5 : 4;
        constexpr double BETWEEN = 1;
        QFont font = painter.font();
        font.setPixelSize(large ? LARGE_DIGIT : DIGIT);
        font.setBold(true);
        const QFontMetricsF metrics(font);
        const QString digit = QString::number(order.first);
        const double digit_height = metrics.tightBoundingRect(digit).height();
        const double over = numbered && !large ? digit_height + BETWEEN : 0;
        const double middle = place.center().y() + 0.5;
        const double top = middle - (high + over) / 2 + over;
        const double left = large ? place.right() + 1 - wide : place.left();
        const double from = order.second ? top : top + high;
        const double to = order.second ? top + high : top;
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(colour);
        painter.drawPolygon(QPolygonF({{left, from}, {left + wide, from}, {left + wide / 2, to}}));
        if (numbered) {
            painter.setFont(font);
            painter.setPen(colour);
            const double digit_width = metrics.horizontalAdvance(digit);
            painter.drawText(large ? QPointF(left - 2 * BETWEEN - digit_width, middle + digit_height / 2) : QPointF(left + (wide - digit_width) / 2, top - BETWEEN), digit);
        }
        painter.restore();
    }

    // both ways, for a column that could be sorted
    void draw_both_ways(QPainter& painter, const QRect& place, const QColor& colour) {
        constexpr double WIDE = 6;
        constexpr double HIGH = 3.5;
        constexpr double BETWEEN = 1;
        const double left = place.right() - WIDE;
        const double middle = place.center().y() + 0.5;
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(colour);
        for (const int way : {-1, 1}) {
            const double base = middle + way * BETWEEN;
            painter.drawPolygon(QPolygonF({{left, base}, {left + WIDE, base}, {left + WIDE / 2, base + way * HIGH}}));
        }
        painter.restore();
    }
}

link_table_delegate::link_table_delegate(link_table* table) : QStyledItemDelegate(table), table(table) {
}

void link_table_delegate::draw_ground(QPainter* painter, const QRect& place, const QModelIndex& index) const {
    const auto [first, last] = table->head_over(index);
    const bool is_first = table->horizontalHeader()->visualIndex(first.column()) == 0;
    const bool is_last = table->horizontalHeader()->visualIndex(last.column()) == index.model()->columnCount() - 1;
    QStyleOptionHeader option;
    option.initFrom(table);
    option.state = (option.state & ~QStyle::State_MouseOver & ~QStyle::State_HasFocus) | QStyle::State_Raised | QStyle::State_Horizontal;
    if (table->is_hovered(first)) {
        option.state |= QStyle::State_MouseOver;
    }
    option.orientation = Qt::Horizontal;
    option.section = first.column();
    option.position = is_first ? QStyleOptionHeader::Beginning : is_last ? QStyleOptionHeader::End : QStyleOptionHeader::Middle;
    // the columns meet in the middle of the gap between them
    const int half = table->get_gap() / 2;
    option.rect = table->visualRect(first).united(table->visualRect(last)).adjusted(is_first ? 0 : -half, 0, is_last ? 0 : -half, 0);
    // every cell draws its part, a later one would cover the name
    painter->save();
    painter->setClipRect(place.adjusted(index == first ? -half : 0, 0, 0, 0), Qt::IntersectClip);
    table->style()->drawControl(QStyle::CE_HeaderSection, &option, painter, table);
    painter->restore();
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
        const bool is_head = table->is_sort_head(index.row());
        if (is_head) {
            draw_ground(painter, place, index);
        }
        place.setWidth(place.width() - table->get_gap());
        if (is_head && index.column() == 0) {
            place.setLeft(place.left() + link_table::HEAD_INSET);
        }
        const std::optional<std::pair<int, bool>> order = cell->is_head() && table->get_rows().is_head(index.row()) ? table->sorted_by(index) : std::nullopt;
        const bool could_be_sorted = is_head && cell->is_head() && !cell->get_text().isEmpty() && table->has_large_signs();
        if (order || could_be_sorted) {
            const bool large = table->has_large_signs();
            const int size = large ? link_table::LARGE_ORDER_SIZE : link_table::ORDER_SIZE;
            const int wide = cell->get_look() == table_cell::look::icon ? link_table::ICON_SIZE : table->fontMetrics().horizontalAdvance(cell->get_text());
            const bool after = cell->get_look() == table_cell::look::left_head;
            // alone the arrow stands right after the name
            const int free = large && after && !(order && table->is_sorted_by_more()) ? LONE_SHIFT : 0;
            const int left = after ? place.left() + wide + link_table::ORDER_GAP - free : place.right() + 1 - wide - (large ? link_table::ORDER_GAP : link_table::TIGHT_ORDER_GAP) - size;
            const QRect sign(left, place.top(), size, place.height());
            if (order) {
                draw_order(*painter, sign, colour, *order, table->is_sorted_by_more(), large);
            }
            else {
                draw_both_ways(*painter, sign, muted_colour(palette));
            }
        }
        const QColor head_colour = order || table->is_hovered(index) ? colour : muted_colour(palette);
        switch (cell->get_look()) {
            case table_cell::look::plain: break;
            case table_cell::look::quiet: colour = muted_colour(palette); break;
            case table_cell::look::number: side = Qt::AlignRight; break;
            case table_cell::look::head:
                side = Qt::AlignRight;
                colour = head_colour;
                break;
            case table_cell::look::left_head: colour = head_colour; break;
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
                font.setUnderline(table->is_hovered(index));
                for (std::size_t number = 0; const QRect& icon : table->icon_places(index)) {
                    const link_table_model& rows = table->get_rows();
                    const thing_look& look = number == 0 ? rows.look_at(*cell->get_subject()) : rows.more_looks_at(*cell->get_subject()).at(number - 1);
                    painter->drawPixmap(icon.topLeft(), look.draw(link_table::ICON_SIZE, table->devicePixelRatioF()));
                    place.setLeft(icon.right() + 1 + link_table::ICON_GAP);
                    number++;
                }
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
