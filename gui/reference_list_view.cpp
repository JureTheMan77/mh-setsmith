#include "reference_list_view.h"

#include <QHeaderView>
#include <QPainter>

#include "card_colours.h"
#include "reference_list_model.h"

namespace {
    constexpr int INDENT = 14;
}

reference_list_view::reference_list_view(QWidget* parent) : QTreeView(parent) {
    setHeaderHidden(true);
    header()->setStretchLastSection(true);
    setUniformRowHeights(true);
    setIndentation(INDENT);
    // one click does it
    setExpandsOnDoubleClick(false);
    connect(this, &QTreeView::clicked, this, [this](const QModelIndex& index) {
        if (index.data(reference_list_model::heading_role).toBool()) {
            setExpanded(index, !isExpanded(index));
        }
    });
}

QItemSelectionModel::SelectionFlags reference_list_view::selectionCommand(const QModelIndex& index, const QEvent* event) const {
    return index.data(reference_list_model::heading_role).toBool() ? QItemSelectionModel::NoUpdate : QTreeView::selectionCommand(index, event);
}

void reference_list_view::drawRow(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    if (index.data(reference_list_model::heading_role).toBool()) {
        const QColor ground = blended(palette().color(QPalette::Base), palette().color(QPalette::Text), CARD_TINT);
        painter->fillRect(QRect(0, option.rect.top(), viewport()->width(), option.rect.height() - 1), ground);
    }
    QTreeView::drawRow(painter, option, index);
}
