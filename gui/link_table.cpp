#include "link_table.h"

#include <algorithm>
#include <numeric>
#include <utility>

#include <QHeaderView>
#include <QMouseEvent>

#include "link_table_delegate.h"

namespace {
    constexpr int ROW_GAP = 4;
    constexpr int HEADING_GAP = 6; // above a heading
    // the first column stays at least this wide
    constexpr int LEAST_NAME = 70;
}

link_table::link_table(std::shared_ptr<const reference_data> data, const int columns, QWidget* parent)
    : QTableView(parent), rows(new link_table_model(std::move(data), columns, this)), widths(static_cast<std::size_t>(columns), 0) {
    setModel(rows);
    setItemDelegate(new link_table_delegate(this));
    setFrameShape(QFrame::NoFrame);
    setShowGrid(false);
    setSelectionMode(QAbstractItemView::NoSelection);
    setFocusPolicy(Qt::NoFocus);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    viewport()->setAutoFillBackground(false);
    viewport()->setMouseTracking(true);
    horizontalHeader()->hide();
    horizontalHeader()->setMinimumSectionSize(1);
    verticalHeader()->hide();
    verticalHeader()->setMinimumSectionSize(1);
    verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
}

QFont link_table::heading_font() const {
    QFont out = font();
    out.setBold(true);
    return out;
}

void link_table::add_row(std::vector<table_cell> cells) {
    rows->add_row(std::move(cells));
}

void link_table::add_heading(const QString& text) {
    rows->add_heading(text);
    setSpan(rows->rowCount() - 1, 0, 1, rows->columnCount());
}

void link_table::finish() {
    measure();
    updateGeometry();
}

void link_table::measure() {
    std::ranges::fill(widths, 0);
    const QFontMetrics heading(heading_font());
    const int line = std::max(ICON_SIZE, fontMetrics().height()) + ROW_GAP;
    verticalHeader()->setDefaultSectionSize(line);
    int height = 0;
    int widest_heading = 0;
    for (int row = 0; row < rows->rowCount(); row++) {
        const bool is_heading = rows->is_heading(row);
        const int needed = is_heading && row > 0 ? line + HEADING_GAP : line;
        if (needed != line) {
            verticalHeader()->resizeSection(row, needed);
        }
        height += needed;
        if (is_heading) {
            widest_heading = std::max(widest_heading, heading.horizontalAdvance(rows->index(row, 0).data().toString()) + 1);
            continue;
        }
        for (int column = 0; column < rows->columnCount(); column++) {
            const table_cell& cell = *rows->cell_at(rows->index(row, column));
            int& width = widths.at(static_cast<std::size_t>(column));
            if (cell.get_look() == table_cell::look::icon) {
                width = std::max(width, ICON_SIZE + gap);
                continue;
            }
            const int icon = cell.get_subject() || !cell.get_mark().isNull() ? ICON_SIZE + ICON_GAP : 0;
            // the advance is rounded
            width = std::max(width, icon + fontMetrics().horizontalAdvance(cell.get_text()) + 1 + gap);
        }
    }
    const int all = std::accumulate(widths.begin(), widths.end(), 0);
    widths.back() += std::max(0, widest_heading - all);
    setFixedHeight(height);
    fit_columns();
}

void link_table::fit_columns() {
    const int others = std::accumulate(widths.begin() + 1, widths.end(), 0);
    for (int column = 0; column < rows->columnCount(); column++) {
        const int width = widths.at(static_cast<std::size_t>(column));
        setColumnWidth(column, column == 0 ? std::clamp(viewport()->width() - others, std::min(LEAST_NAME, width), width) : width);
    }
}

QSize link_table::sizeHint() const {
    return {std::accumulate(widths.begin(), widths.end(), 0), height()};
}

QSize link_table::minimumSizeHint() const {
    const int all = sizeHint().width();
    return {all - widths.front() + std::min(LEAST_NAME, widths.front()), height()};
}

QModelIndex link_table::link_at(const QPoint& at) const {
    const QModelIndex index = indexAt(at);
    const table_cell* cell = rows->cell_at(index);
    if (cell == nullptr || !cell->get_subject()) {
        return {};
    }
    const int width = ICON_SIZE + ICON_GAP + fontMetrics().horizontalAdvance(cell->get_text());
    return at.x() <= visualRect(index).left() + width ? index : QModelIndex();
}

void link_table::hover(const QModelIndex& index) {
    if (hovered == index) {
        return;
    }
    hovered = index;
    viewport()->setCursor(index.isValid() ? Qt::PointingHandCursor : Qt::ArrowCursor);
    viewport()->update();
}

void link_table::changeEvent(QEvent* event) {
    QTableView::changeEvent(event);
    if (event->type() == QEvent::FontChange && rows->rowCount() > 0) {
        finish();
    }
}

void link_table::leaveEvent(QEvent* event) {
    hover({});
    QTableView::leaveEvent(event);
}

void link_table::mouseMoveEvent(QMouseEvent* event) {
    hover(link_at(event->position().toPoint()));
}

void link_table::mousePressEvent(QMouseEvent* event) {
    event->setAccepted(event->button() == Qt::LeftButton);
}

void link_table::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) {
        return;
    }
    if (const QModelIndex index = link_at(event->position().toPoint()); index.isValid()) {
        // the table goes with what the click opens
        const user_data::reference_subject subject = *rows->cell_at(index)->get_subject();
        Q_EMIT link_clicked(subject);
    }
}

void link_table::resizeEvent(QResizeEvent* event) {
    QTableView::resizeEvent(event);
    fit_columns();
}

void link_table::wheelEvent(QWheelEvent* event) {
    event->ignore();
}
