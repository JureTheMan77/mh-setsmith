#include "reference_row_delegate.h"

#include <algorithm>
#include <array>

#include <QPainter>

#include "card_colours.h"
#include "reference_list_model.h"
#include "source_words.h"
#include "target_mark.h"

namespace {
    constexpr int PADDING = 6;
    constexpr int ROOM_FOR_NOTES = 220;
    constexpr int MARK = 16;
    constexpr int MARK_GAP = 2;
    constexpr int CHECK = 12; // of a cleared quest
    constexpr int TARGET_EDGE = 5; // below the icons
    constexpr int TARGET_LINE = reference_list_model::TARGET_SIZE + TARGET_EDGE;

    int width_of(const QVariantList& marks) {
        return static_cast<int>(marks.size()) * (MARK + MARK_GAP);
    }

    bool is_tall(const QModelIndex& index) {
        return index.data(reference_list_model::tall_role).toBool();
    }

    // the name, below it everything to slay and what the note says
    void paint_quest(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) {
        const bool selected = (option.state & QStyle::State_Selected) != 0;
        const QColor text = option.palette.color(selected ? QPalette::HighlightedText : QPalette::Text);
        const QColor quiet = selected ? text : muted_colour(option.palette, surface::view);
        const QRect rows = option.rect.adjusted(PADDING, 0, -PADDING, 0);
        const QRect below(rows.left(), rows.bottom() + 1 - TARGET_LINE, rows.width(), TARGET_LINE - TARGET_EDGE);
        painter->save();
        painter->setFont(option.font);
        painter->setPen(text);
        QRect above(rows.left(), rows.top(), rows.width(), rows.height() - TARGET_LINE);
        if (index.data(reference_list_model::cleared_role).toBool()) {
            const QRectF place(above.right() + 1 - CHECK, above.center().y() - CHECK / 2.0, CHECK, CHECK);
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setPen(QPen(selected ? text : good_colour(option.palette, surface::view), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const std::array points = {place.topLeft() + QPointF(1, CHECK * 0.55), place.topLeft() + QPointF(CHECK * 0.4, CHECK - 2), place.topLeft() + QPointF(CHECK - 1, 2)};
            painter->drawPolyline(points.data(), static_cast<int>(points.size()));
            painter->setPen(text);
            above.setWidth(above.width() - CHECK - PADDING);
        }
        painter->drawText(above, Qt::AlignLeft | Qt::AlignVCenter, option.fontMetrics.elidedText(index.data().toString(), Qt::ElideRight, above.width()));
        painter->setPen(quiet);
        const QString note = index.data(reference_list_model::note_role).toString();
        const int note_width = option.fontMetrics.horizontalAdvance(note);
        const std::vector<target_mark> marks = target_marks_in(index.data(reference_list_model::targets_role));
        int left = below.left();
        if (marks.empty()) {
            index.data(Qt::DecorationRole).value<QIcon>().paint(painter, QRect(left, below.top(), MARK, below.height()));
            left += MARK;
        }
        for (const target_mark& mark : marks) {
            mark.get_icon().paint(painter, QRect(left, below.top(), reference_list_model::TARGET_SIZE, below.height()));
            left += reference_list_model::TARGET_SIZE + MARK_GAP;
            if (mark.get_count() > 1) {
                const QString count = source_words::amount(mark.get_count());
                painter->drawText(QRect(left, below.top(), below.right() - left, below.height()), Qt::AlignLeft | Qt::AlignVCenter, count);
                left += option.fontMetrics.horizontalAdvance(count) + 2 * MARK_GAP;
            }
        }
        // the icons come before the note in a narrow list
        if (left + PADDING + note_width <= below.right()) {
            painter->drawText(below, Qt::AlignRight | Qt::AlignVCenter, note);
        }
        painter->restore();
    }
}

QString reference_row_delegate::note_of(const QStyleOptionViewItem& option, const QModelIndex& index) {
    return option.rect.width() < ROOM_FOR_NOTES ? QString() : index.data(reference_list_model::note_role).toString();
}

void reference_row_delegate::initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const {
    QStyledItemDelegate::initStyleOption(option, index);
    if (is_tall(index)) {
        // only the ground, paint draws the two lines
        option->text.clear();
        option->icon = {};
        option->features &= ~(QStyleOptionViewItem::HasDisplay | QStyleOptionViewItem::HasDecoration);
        return;
    }
    if (const QString note = note_of(*option, index); !note.isEmpty()) {
        const int room = option->rect.width() - option->decorationSize.width() - option->fontMetrics.horizontalAdvance(note) - 4 * PADDING;
        option->text = option->fontMetrics.elidedText(option->text, Qt::ElideRight, room);
    }
    if (const QVariantList marks = index.data(reference_list_model::weakness_role).toList(); !marks.isEmpty()) {
        const int room = option->rect.width() - option->decorationSize.width() - width_of(marks) - 4 * PADDING;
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
    if (is_tall(index)) {
        paint_quest(painter, option, index);
        return;
    }
    const QVariantList marks = index.data(reference_list_model::weakness_role).toList();
    QRect place(option.rect.right() - PADDING - width_of(marks), option.rect.top(), MARK, option.rect.height());
    for (const QVariant& mark : marks) {
        mark.value<QIcon>().paint(painter, place);
        place.translate(MARK + MARK_GAP, 0);
    }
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
    const int line = std::max(22, option.fontMetrics.height() + 8);
    return {size.width(), is_tall(index) ? line + TARGET_LINE : line};
}
