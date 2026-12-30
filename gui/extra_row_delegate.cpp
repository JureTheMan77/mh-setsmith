#include "extra_row_delegate.h"

#include <QPushButton>

#include "card_colours.h"
#include "extra_row.h"

extra_row_delegate::extra_row_delegate(QObject* parent) : QStyledItemDelegate(parent), row_height(QPushButton(qtTrId("common.add")).sizeHint().height()) {
}

QSize extra_row_delegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const {
    // the place of a panel has its own height
    if (index.parent().isValid()) {
        return QStyledItemDelegate::sizeHint(option, index);
    }
    if (index.column() == 0) {
        return {0, row_height};
    }
    if (option.font != measured_font) {
        widths.clear();
        measured_font = option.font;
    }
    const QString text = index.data().toString();
    auto width = widths.constFind(text);
    if (width == widths.constEnd()) {
        width = widths.insert(text, QStyledItemDelegate::sizeHint(option, index).width());
    }
    return {*width, row_height};
}

void extra_row_delegate::initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const {
    QStyledItemDelegate::initStyleOption(option, index);
    if (index.data(extra_row::MUTED_ROLE).toBool()) {
        option->palette.setColor(QPalette::Text, muted_colour(option->palette, surface::view));
    }
}
