#include "reference_row_delegate.h"

#include <algorithm>

#include <QPainter>

#include "card_colours.h"
#include "reference_list_model.h"

namespace {
    constexpr int PADDING = 6;
    constexpr int ROOM_FOR_NOTES = 220;
}

QString reference_row_delegate::note_of(const QStyleOptionViewItem& option, const QModelIndex& index) {
    return option.rect.width() < ROOM_FOR_NOTES ? QString() : index.data(reference_list_model::note_role).toString();
}

void reference_row_delegate::initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const {
    QStyledItemDelegate::initStyleOption(option, index);
    if (const QString note = note_of(*option, index); !note.isEmpty()) {
        const int room = option->rect.width() - option->decorationSize.width() - option->fontMetrics.horizontalAdvance(note) - 4 * PADDING;
        option->text = option->fontMetrics.elidedText(option->text, Qt::ElideRight, room);
    }
}

void reference_row_delegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    if (index.data(reference_list_model::heading_role).toBool()) {
        painter->save();
        QFont bold = option.font;
        bold.setBold(true);
        painter->setFont(bold);
        painter->setPen(option.palette.color(QPalette::Active, QPalette::Text));
        painter->drawText(option.rect.adjusted(PADDING, 0, -PADDING, 0), Qt::AlignLeft | Qt::AlignVCenter, index.data().toString());
        painter->restore();
        return;
    }
    QStyledItemDelegate::paint(painter, option, index);
    const QString note = note_of(option, index);
    if (note.isEmpty()) {
        return;
    }
    painter->save();
    painter->setFont(option.font);
    painter->setPen((option.state & QStyle::State_Selected) != 0 ? option.palette.color(QPalette::HighlightedText) : muted_colour(option.palette, surface::view));
    painter->drawText(option.rect.adjusted(0, 0, -PADDING, 0), Qt::AlignRight | Qt::AlignVCenter, note);
    painter->restore();
}

QSize reference_row_delegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const {
    const QSize size = QStyledItemDelegate::sizeHint(option, index);
    return {size.width(), std::max(22, option.fontMetrics.height() + 8)};
}
