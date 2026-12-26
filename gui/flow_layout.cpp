#include "flow_layout.h"

#include <algorithm>

#include <QWidget>

flow_layout::flow_layout(const int spacing, QWidget* parent, const order kind) : QLayout(parent), spacing(spacing), kind(kind) {
    setContentsMargins(0, 0, 0, 0);
}

flow_layout::~flow_layout() = default;

void flow_layout::addItem(QLayoutItem* item) {
    items.emplace_back(item);
}

int flow_layout::count() const {
    return static_cast<int>(items.size());
}

QLayoutItem* flow_layout::itemAt(const int index) const {
    return index >= 0 && index < count() ? items.at(index).get() : nullptr;
}

QLayoutItem* flow_layout::takeAt(const int index) {
    if (index < 0 || index >= count()) {
        return nullptr;
    }
    QLayoutItem* taken = items.at(index).release();
    items.erase(items.begin() + index);
    return taken;
}

Qt::Orientations flow_layout::expandingDirections() const {
    return {};
}

bool flow_layout::hasHeightForWidth() const {
    return true;
}

int flow_layout::heightForWidth(const int width) const {
    return arrange(QRect(0, 0, width, 0), false);
}

QSize flow_layout::minimumSize() const {
    QSize size;
    for (const std::unique_ptr<QLayoutItem>& item : items) {
        size = size.expandedTo(item->minimumSize());
    }
    const QMargins margins = contentsMargins();
    return size + QSize(margins.left() + margins.right(), margins.top() + margins.bottom());
}

QSize flow_layout::sizeHint() const {
    // everything in one row
    int width = 0;
    int height = 0;
    for (const QLayoutItem* item : shown_items()) {
        width += item->sizeHint().width() + (width > 0 ? spacing : 0);
        height = std::max(height, item->sizeHint().height());
    }
    const QMargins margins = contentsMargins();
    return {width + margins.left() + margins.right(), height + margins.top() + margins.bottom()};
}

void flow_layout::setGeometry(const QRect& area) {
    QLayout::setGeometry(area);
    arrange(area, true);
}

std::vector<QLayoutItem*> flow_layout::shown_items() const {
    std::vector<QLayoutItem*> shown;
    for (const std::unique_ptr<QLayoutItem>& item : items) {
        if (!item->isEmpty()) {
            shown.push_back(item.get());
        }
    }
    return shown;
}

std::size_t flow_layout::row_count(const std::vector<QLayoutItem*>& shown, const int width) const {
    for (std::size_t rows = 1; rows < shown.size(); rows++) {
        int taken = -spacing;
        for (std::size_t first = 0; first < shown.size(); first += rows) {
            int column = 0;
            for (std::size_t index = first; index < std::min(first + rows, shown.size()); index++) {
                column = std::max(column, shown.at(index)->sizeHint().width());
            }
            taken += column + spacing;
        }
        if (taken <= width) {
            return rows;
        }
    }
    return std::max<std::size_t>(shown.size(), 1);
}

int flow_layout::arrange_rows(const QRect& inner, const bool apply) const {
    int x = inner.x();
    int y = inner.y();
    int row_height = 0;
    for (QLayoutItem* item : shown_items()) {
        const QSize hint = item->sizeHint();
        if (x > inner.x() && x + hint.width() > inner.right() + 1) {
            x = inner.x();
            y += row_height + spacing;
            row_height = 0;
        }
        if (apply) {
            item->setGeometry(QRect(QPoint(x, y), hint));
        }
        x += hint.width() + spacing;
        row_height = std::max(row_height, hint.height());
    }
    return y + row_height;
}

int flow_layout::arrange_columns(const QRect& inner, const bool apply) const {
    const std::vector<QLayoutItem*> shown = shown_items();
    const std::size_t rows = row_count(shown, inner.width());
    std::vector<int> heights(rows, 0);
    for (std::size_t index = 0; index < shown.size(); index++) {
        int& height = heights.at(index % rows);
        height = std::max(height, shown.at(index)->sizeHint().height());
    }
    int bottom = inner.y();
    int x = inner.x();
    for (std::size_t first = 0; first < shown.size(); first += rows) {
        int y = inner.y();
        int column = 0;
        for (std::size_t index = first; index < std::min(first + rows, shown.size()); index++) {
            const QSize hint = shown.at(index)->sizeHint();
            if (apply) {
                shown.at(index)->setGeometry(QRect(QPoint(x, y), hint));
            }
            column = std::max(column, hint.width());
            bottom = std::max(bottom, y + heights.at(index - first));
            y += heights.at(index - first) + spacing;
        }
        x += column + spacing;
    }
    return bottom;
}

int flow_layout::arrange(const QRect& area, const bool apply) const {
    const QRect inner = area.marginsRemoved(contentsMargins());
    return (kind == order::by_columns ? arrange_columns(inner, apply) : arrange_rows(inner, apply)) - area.y() + contentsMargins().bottom();
}
