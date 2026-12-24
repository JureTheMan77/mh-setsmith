#include "flow_layout.h"

#include <algorithm>
#include <numeric>

#include <QWidget>

flow_layout::flow_layout(const int spacing, QWidget* parent, const rows kind) : QLayout(parent), spacing(spacing), kind(kind) {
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
    for (const std::unique_ptr<QLayoutItem>& item : items) {
        if (item->isEmpty()) {
            continue;
        }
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

std::vector<int> flow_layout::column_widths(const int width) const {
    std::vector<int> hints;
    for (const std::unique_ptr<QLayoutItem>& item : items) {
        if (!item->isEmpty()) {
            hints.push_back(item->sizeHint().width());
        }
    }
    for (std::size_t count = hints.size(); count > 1; count--) {
        std::vector<int> widths(count, 0);
        for (std::size_t index = 0; index < hints.size(); index++) {
            int& column = widths.at(index % count);
            column = std::max(column, hints.at(index));
        }
        if (std::accumulate(widths.begin(), widths.end(), static_cast<int>(count - 1) * spacing) <= width) {
            return widths;
        }
    }
    return {hints.empty() ? 0 : std::ranges::max(hints)};
}

int flow_layout::arrange(const QRect& area, const bool apply) const {
    const QRect inner = area.marginsRemoved(contentsMargins());
    int x = inner.x();
    int y = inner.y();
    int row_height = 0;
    const std::vector<int> columns = kind == rows::in_columns ? column_widths(inner.width()) : std::vector<int>();
    std::size_t column = 0;
    for (const std::unique_ptr<QLayoutItem>& item : items) {
        // a hidden widget takes no place
        if (item->isEmpty()) {
            continue;
        }
        const QSize hint = item->sizeHint();
        if (columns.empty() ? x > inner.x() && x + hint.width() > inner.right() + 1 : column == columns.size()) {
            x = inner.x();
            y += row_height + spacing;
            row_height = 0;
            column = 0;
        }
        if (apply) {
            item->setGeometry(QRect(QPoint(x, y), hint));
        }
        x += (columns.empty() ? hint.width() : columns.at(column++)) + spacing;
        row_height = std::max(row_height, hint.height());
    }
    return y + row_height - area.y() + contentsMargins().bottom();
}
