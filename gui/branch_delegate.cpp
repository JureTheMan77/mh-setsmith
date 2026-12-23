#include "branch_delegate.h"

#include <algorithm>

#include <QApplication>
#include <QPainter>

#include "extra_row.h"

void branch_delegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    const int bold_length = index.data(extra_row::BOLD_ROLE).toInt();
    if (bold_length <= 0) {
        QStyledItemDelegate::paint(painter, option, index);
        return;
    }
    QStyleOptionViewItem item = option;
    initStyleOption(&item, index);
    const QWidget* widget = option.widget;
    QStyle* style = widget != nullptr ? widget->style() : QApplication::style();
    const QString text = item.text;
    // the style draws the row without its text
    item.text.clear();
    style->drawControl(QStyle::CE_ItemViewItem, &item, painter, widget);
    const int margin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, &item, widget) + 1;
    QRect place = item.rect.adjusted(margin, 0, -margin, 0);
    const auto draw = [&](const QFont& font, const QString& part) {
        const QFontMetrics metrics(font);
        painter->setFont(font);
        painter->drawText(place, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, metrics.elidedText(part, Qt::ElideRight, place.width()));
        place.setLeft(place.left() + metrics.horizontalAdvance(part));
    };
    QPalette::ColorGroup group = QPalette::Disabled;
    if ((item.state & QStyle::State_Enabled) != 0) {
        group = (item.state & QStyle::State_Active) != 0 ? QPalette::Active : QPalette::Inactive;
    }
    painter->save();
    painter->setClipRect(item.rect, Qt::IntersectClip);
    painter->setPen(item.palette.color(group, (item.state & QStyle::State_Selected) != 0 ? QPalette::HighlightedText : QPalette::Text));
    QFont bold = item.font;
    bold.setBold(true);
    draw(bold, text.first(std::min<qsizetype>(bold_length, text.size())));
    if (place.width() > 0) {
        draw(item.font, text.sliced(std::min<qsizetype>(bold_length, text.size())));
    }
    painter->restore();
}
