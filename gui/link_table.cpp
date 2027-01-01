#include "link_table.h"

#include <algorithm>
#include <numeric>
#include <utility>

#include <QHeaderView>
#include <QMouseEvent>

#include "link_table_delegate.h"
#include "route_graph.h"

namespace {
    constexpr int ROW_GAP = 4;
    constexpr int HEADING_GAP = 6; // above a heading
    constexpr int LEAST_AFTER_ICONS = 40; // of a name after several icons
}

link_table::link_table(std::shared_ptr<const reference_data> data, const int columns, QWidget* parent)
    : QTableView(parent), rows(new link_table_model(std::move(data), columns, this)), widths(static_cast<std::size_t>(columns), 0), pictures(widths.size(), 0) {
    setModel(rows);
    rows->set_is_cut([this](const QModelIndex& index) { return !rows->is_heading(index.row()) && width_of(*rows->cell_at(index)) + shown_gap > columnWidth(index.column()); });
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

int link_table::width_of(const table_cell& cell) const {
    if (cell.get_look() == table_cell::look::icon) {
        return ICON_SIZE;
    }
    if (cell.get_graph() != nullptr) {
        return route_graph::WIDTH;
    }
    const bool with_sign = cell.get_subject() && findable.contains(*cell.get_subject());
    // the advance is rounded
    return (with_sign ? SIGN_GAP + SIGN_SIZE : 0) + (rows->has_icon(cell) ? ICON_SIZE + ICON_GAP : 0) + fontMetrics().horizontalAdvance(cell.get_text()) + 1 + more_width(cell);
}

int link_table::more_width(const table_cell& cell) const {
    return cell.get_subject() ? static_cast<int>(rows->more_looks_at(*cell.get_subject()).size()) * (ICON_GAP + ICON_SIZE) : 0;
}

std::vector<QRect> link_table::icon_places(const QModelIndex& index) const {
    const table_cell* cell = rows->cell_at(index);
    std::vector<QRect> out;
    if (cell == nullptr || !cell->get_subject() || !rows->has_icon(*cell)) {
        return out;
    }
    const QRect place = visualRect(index);
    for (std::size_t number = 0; number <= rows->more_looks_at(*cell->get_subject()).size(); number++) {
        out.emplace_back(place.left() + static_cast<int>(number) * (ICON_SIZE + ICON_GAP), place.top() + (place.height() - ICON_SIZE) / 2, ICON_SIZE, ICON_SIZE);
    }
    return out;
}

void link_table::measure() {
    std::ranges::fill(widths, 0);
    std::ranges::fill(pictures, 0);
    const QFontMetrics heading(heading_font());
    const int line = std::max(ICON_SIZE, fontMetrics().height()) + ROW_GAP;
    verticalHeader()->setDefaultSectionSize(line);
    int height = 0;
    int widest_heading = 0;
    for (int row = 0; row < rows->rowCount(); row++) {
        const bool is_heading = rows->is_heading(row);
        int needed = is_heading && row > 0 ? line + HEADING_GAP : line;
        for (int column = 0; !is_heading && column < rows->columnCount(); column++) {
            if (const route_graph* graph = rows->cell_at(rows->index(row, column))->get_graph()) {
                needed = std::max(needed, graph->get_height() + ROW_GAP);
            }
        }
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
            width = std::max(width, width_of(cell) + gap);
            if (const int more = more_width(cell); more > 0) {
                int& icons = pictures.at(static_cast<std::size_t>(column));
                icons = std::max(icons, ICON_SIZE + more + LEAST_AFTER_ICONS);
            }
        }
    }
    const int all = std::accumulate(widths.begin(), widths.end(), 0);
    widths.back() += std::max(0, widest_heading - all);
    setFixedHeight(height);
    fit_columns();
}

std::pair<int, std::vector<int>> link_table::fitted(const int room) const {
    std::vector<int> shown = widths;
    const int count = static_cast<int>(shown.size());
    int missing = std::accumulate(shown.begin(), shown.end(), 0) - room;
    const int closer = std::clamp((missing + count - 1) / count, 0, std::max(0, gap - LEAST_GAP));
    for (int& width : shown) {
        width -= closer;
    }
    missing -= closer * count;
    for (const auto& [column, least] : giving) {
        int& width = shown.at(static_cast<std::size_t>(column));
        const int given = std::clamp(missing, 0, std::max(0, width - std::max(least, pictures.at(static_cast<std::size_t>(column)))));
        width -= given;
        missing -= given;
    }
    return {gap - closer, shown};
}

void link_table::fit_columns() {
    const auto [new_gap, shown] = fitted(viewport()->width());
    shown_gap = new_gap;
    for (int column = 0; column < rows->columnCount(); column++) {
        setColumnWidth(column, shown.at(static_cast<std::size_t>(column)));
    }
}

void link_table::set_condition(const int column) {
    giving = {{column + 1, 0}, {column, LEAST_NAME}, {0, LEAST_NAME}};
}

QSize link_table::sizeHint() const {
    return {std::accumulate(widths.begin(), widths.end(), 0), height()};
}

QSize link_table::minimumSizeHint() const {
    const std::vector<int> least = fitted(0).second;
    return {std::accumulate(least.begin(), least.end(), 0), height()};
}

QModelIndex link_table::link_at(const QPoint& at) const {
    const QModelIndex index = indexAt(at);
    const table_cell* cell = rows->cell_at(index);
    if (cell == nullptr || !cell->get_subject() || sign_at(at).isValid()) {
        return {};
    }
    const int width = (rows->has_icon(*cell) ? ICON_SIZE + ICON_GAP : 0) + fontMetrics().horizontalAdvance(cell->get_text()) + more_width(*cell);
    return at.x() <= visualRect(index).left() + width ? index : QModelIndex();
}

QRect link_table::sign_place(const QModelIndex& index) const {
    const table_cell* cell = rows->cell_at(index);
    if (cell == nullptr || !cell->get_subject() || !findable.contains(*cell->get_subject())) {
        return {};
    }
    const QRect place = visualRect(index);
    // a cut name leaves it at the end
    const int right = std::min(width_of(*cell), place.width() - shown_gap);
    return {place.left() + right - SIGN_SIZE, place.top() + (place.height() - SIGN_SIZE) / 2, SIGN_SIZE, SIGN_SIZE};
}

QModelIndex link_table::sign_at(const QPoint& at) const {
    const QModelIndex index = indexAt(at);
    const QRect sign = sign_place(index);
    // the whole height of the row, and some room beside it
    return !sign.isEmpty() && at.x() >= sign.left() - SIGN_GAP / 2 && at.x() <= sign.right() + SIGN_GAP ? index : QModelIndex();
}

void link_table::hover(const QModelIndex& index) {
    if (hovered == index) {
        return;
    }
    hovered = index;
    viewport()->setCursor(index.isValid() || rows->get_told_sign().isValid() ? Qt::PointingHandCursor : Qt::ArrowCursor);
    viewport()->update();
}

void link_table::tell_sign(const QModelIndex& index) {
    if (rows->get_told_sign() == index) {
        return;
    }
    rows->tell_sign(index, index.isValid() && is_sought(*rows->cell_at(index)->get_subject()) ? qtTrId("zone.stop-finding") : qtTrId("zone.find-this"));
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
    tell_sign({});
    hover({});
    QTableView::leaveEvent(event);
}

void link_table::mouseMoveEvent(QMouseEvent* event) {
    tell_sign(sign_at(event->position().toPoint()));
    hover(link_at(event->position().toPoint()));
}

void link_table::mousePressEvent(QMouseEvent* event) {
    event->setAccepted(event->button() == Qt::LeftButton);
}

void link_table::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) {
        return;
    }
    if (const QModelIndex index = sign_at(event->position().toPoint()); index.isValid()) {
        const user_data::reference_subject subject = *rows->cell_at(index)->get_subject();
        Q_EMIT find_clicked(subject);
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
