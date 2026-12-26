#include "weapon_delegate.h"

#include <algorithm>
#include <vector>

#include <QApplication>
#include <QPainter>
#include <QStyle>

#include "card_colours.h"
#include "note_drawing.h"
#include "sharpness_drawing.h"
#include "weapon_filter.h"
#include "weapon_table_model.h"

namespace {
    constexpr int MARGIN = 6;
    constexpr int GAP = 5;
    constexpr int ICON = 20;
    constexpr int NOTES = 3;

    QFont font_of(const QStyleOptionViewItem& option, const cell_piece& piece) {
        QFont font = option.font;
        font.setBold(piece.is_bold() || piece.get_look() == cell_piece::look::good || piece.get_look() == cell_piece::look::bad);
        return font;
    }

    int width_of(const QStyleOptionViewItem& option, const cell_piece& piece) {
        return (piece.get_icon().isNull() ? 0 : ICON + 3) + QFontMetrics(font_of(option, piece)).horizontalAdvance(piece.get_text());
    }

    int width_of(const QStyleOptionViewItem& option, const std::vector<cell_piece>& pieces) {
        int width = pieces.empty() ? 0 : -GAP;
        for (const cell_piece& piece : pieces) {
            width += width_of(option, piece) + GAP;
        }
        return width;
    }

    QColor colour_of(const QPalette& palette, const cell_piece::look look) {
        switch (look) {
        case cell_piece::look::muted:
            return muted_colour(palette, surface::view);
        case cell_piece::look::good:
            return good_colour(palette, surface::view);
        case cell_piece::look::bad:
            return bad_colour(palette, surface::view);
        case cell_piece::look::plain:
            break;
        }
        return palette.color(QPalette::Text);
    }
}

weapon_delegate::weapon_delegate(const weapon_table_model* table, const weapon_filter* filter, QObject* parent)
    : QStyledItemDelegate(parent), table(table), filter(filter) {
}

void weapon_delegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    const QModelIndex source = filter->mapToSource(index);
    const weapon_table_model::column column = table->column_at(source.column());
    if (column == weapon_table_model::column::name) {
        QStyledItemDelegate::paint(painter, option, index);
        return;
    }
    QStyleOptionViewItem ground = option;
    initStyleOption(&ground, index);
    ground.text.clear();
    const QStyle* style = option.widget != nullptr ? option.widget->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &ground, painter, option.widget);

    painter->save();
    painter->setClipRect(option.rect);
    const QRect inside = option.rect.adjusted(MARGIN, 0, -MARGIN, 0);
    if (column == weapon_table_model::column::sharpness && !table->kind_at(source.row())) {
        const user_data::weapon_in_set& values = table->entry_at(source.row()).get_values();
        if (values.get_with_skills().get_sharpness()) {
            QRect bar(QPoint(), sharpness_bar_size());
            bar.moveCenter(inside.center());
            bar.moveLeft(inside.left());
            const bool dark = option.palette.color(QPalette::Base).lightness() < option.palette.color(QPalette::Text).lightness();
            draw_sharpness(*painter, bar, *values.get_with_skills().get_sharpness(), values.sharpness_change(), dark);
        }
        painter->restore();
        return;
    }
    const bool selected = (option.state & QStyle::State_Selected) != 0;
    if (column == weapon_table_model::column::notes && !table->kind_at(source.row())) {
        draw_notes(*painter, inside, table->entry_at(source.row()).get_songs()->get_notes(),
                   selected ? option.palette.color(QPalette::HighlightedText) : muted_colour(option.palette, surface::view));
        painter->restore();
        return;
    }
    const std::vector<cell_piece> pieces = table->pieces_of(source);
    const bool right = (ground.displayAlignment & Qt::AlignRight) != 0;
    int left = right ? inside.right() + 1 - width_of(option, pieces) : inside.left();
    for (const cell_piece& piece : pieces) {
        const int width = width_of(option, piece);
        QRect place(left, inside.top(), width, inside.height());
        if (!piece.get_icon().isNull()) {
            piece.get_icon().paint(painter, QRect(place.left(), place.center().y() - ICON / 2 + 1, ICON, ICON));
            place.setLeft(place.left() + ICON + 3);
        }
        painter->setFont(font_of(option, piece));
        // the tones are made for the ground of the list, not for the highlight
        painter->setPen(selected ? option.palette.color(QPalette::HighlightedText) : colour_of(option.palette, piece.get_look()));
        painter->drawText(place, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, piece.get_text());
        left += width + GAP;
    }
    painter->restore();
}

QSize weapon_delegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const {
    const QModelIndex source = filter->mapToSource(index);
    QSize size = QStyledItemDelegate::sizeHint(option, index);
    // every row has the height of the bar with its frame
    size.setHeight(std::max(size.height(), sharpness_size().height()));
    if (table->column_at(source.column()) == weapon_table_model::column::sharpness) {
        size.setWidth(sharpness_size().width() + 2 * MARGIN);
    } else if (table->column_at(source.column()) == weapon_table_model::column::notes) {
        size.setWidth(notes_size(NOTES).width() + 2 * MARGIN);
    } else if (table->column_at(source.column()) != weapon_table_model::column::name) {
        size.setWidth(width_of(option, table->pieces_of(source)) + 2 * MARGIN);
    }
    return size;
}
