#include "link_table.h"

#include <algorithm>
#include <numeric>
#include <utility>

#include <QHeaderView>
#include <QMouseEvent>
#include <QScrollArea>

#include "link_table_delegate.h"
#include "pinned_head.h"

namespace {
    constexpr int ROW_GAP = 4;
    constexpr int HEADING_GAP = 6; // above a heading
    constexpr int LINE_ROOM = 4; // of a row with a line
    constexpr int LEAST_GROUP = 40; // of the group of a row in a narrow panel
    constexpr int LEAST_AFTER_ICONS = 40; // of a name after several icons
}

link_table::link_table(std::shared_ptr<const reference_data> data, const int columns, QWidget* parent)
    : QTableView(parent), rows(new link_table_model(std::move(data), columns, this)), pinned(new pinned_head(this)), widths(static_cast<std::size_t>(columns), 0), order_rooms(widths.size(), 0), pictures(widths.size(), 0) {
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

void link_table::add_row(std::vector<table_cell> cells, const link_table_model::row_kind row_kind) {
    rows->add_row(std::move(cells), row_kind);
}

void link_table::add_head(const table_kind new_kind, std::vector<table_cell> cells, const bool tells_more) {
    kind = new_kind;
    needs_head = tells_more;
    rows->set_sorts();
    add_row(std::move(cells), link_table_model::row_kind::head);
}

void link_table::set_order(const table_order& new_order) {
    order = new_order;
    // another row is under the mouse
    tell_sign({});
    hover({});
    sort_rows();
}

void link_table::sort_rows() {
    QHeaderView* header = horizontalHeader();
    const bool was_flat = rows->is_flat();
    if (was_flat) {
        // the columns go back before one of them is gone
        header->moveSection(1, rows->columnCount() - 1);
    }
    const bool is_new = rows->sort(order);
    if (rows->is_flat()) {
        header->moveSection(rows->columnCount() - 1, 1);
    }
    if (is_new) {
        set_spans();
        measure();
        updateGeometry();
    }
    pin_head();
}

const QWidget* link_table::panel() const {
    for (const QWidget* around = parentWidget(); around != nullptr; around = around->parentWidget()) {
        if (const auto* area = qobject_cast<const QScrollArea*>(around)) {
            return area->viewport();
        }
    }
    return this;
}

void link_table::pin_head() {
    for (int row = 0; kind && row < rows->rowCount(); row++) {
        if (rows->is_head(row)) {
            pinned->place(row, panel() == this ? 0 : viewport()->mapFrom(panel(), QPoint()).y());
            return;
        }
    }
    pinned->hide();
}

void link_table::add_heading(const QString& text, const QString& group) {
    rows->add_heading(text, group.isEmpty() ? text : group);
    setSpan(rows->rowCount() - 1, 0, 1, rows->columnCount());
}

void link_table::set_spans() {
    clearSpans();
    for (int row = 0; row < rows->rowCount(); row++) {
        if (rows->is_heading(row)) {
            setSpan(row, 0, 1, rows->columnCount());
        }
    }
}

void link_table::finish() {
    if (!needs_head && !rows->has_order()) {
        rows->drop_head();
        set_spans();
    }
    rows->add_groups();
    sort_rows();
    measure();
    updateGeometry();
}

int link_table::width_of(const table_cell& cell) const {
    if (cell.get_look() == table_cell::look::icon) {
        return ICON_SIZE;
    }
    // the sign of the order stands after a head of names, before the others the gap of the column has room for it
    if (kind && cell.get_look() == table_cell::look::left_head) {
        return fontMetrics().horizontalAdvance(cell.get_text()) + 1 + ORDER_GAP + ORDER_SIZE;
    }
    const bool with_sign = cell.get_subject() && findable.contains(*cell.get_subject());
    // the advance is rounded
    return (with_sign ? SIGN_GAP + SIGN_SIZE : 0) + (rows->has_icon(cell) ? ICON_SIZE + ICON_GAP : 0) + fontMetrics().horizontalAdvance(cell.get_text()) + 1 + more_width(cell);
}

int link_table::more_width(const table_cell& cell) const {
    return cell.get_subject() ? static_cast<int>(rows->more_looks_at(*cell.get_subject()).size()) * (ICON_GAP + ICON_SIZE) : 0;
}

QRect link_table::beside_line(const QRect& place, const int row) const {
    switch (rows->line_of(row)) {
        case link_table_model::row_line::none: break;
        case link_table_model::row_line::below: return place.adjusted(0, 0, 0, -LINE_ROOM);
        case link_table_model::row_line::faint_above: return place.adjusted(0, LINE_ROOM, 0, 0);
    }
    return place;
}

std::vector<QRect> link_table::icon_places(const QModelIndex& index) const {
    const table_cell* cell = rows->cell_at(index);
    std::vector<QRect> out;
    if (cell == nullptr || !cell->get_subject() || !rows->has_icon(*cell)) {
        return out;
    }
    const QRect place = beside_line(visualRect(index), index.row());
    for (std::size_t number = 0; number <= rows->more_looks_at(*cell->get_subject()).size(); number++) {
        out.emplace_back(place.left() + static_cast<int>(number) * (ICON_SIZE + ICON_GAP), place.top() + (place.height() - ICON_SIZE) / 2, ICON_SIZE, ICON_SIZE);
    }
    return out;
}

void link_table::measure() {
    const auto columns = static_cast<std::size_t>(rows->columnCount());
    widths.assign(columns, 0);
    pictures.assign(columns, 0);
    only_numbers.assign(columns, true);
    const QFontMetrics heading(heading_font());
    const int line = std::max(ICON_SIZE, fontMetrics().height()) + ROW_GAP;
    verticalHeader()->setDefaultSectionSize(line);
    int height = 0;
    int widest_heading = 0;
    for (int row = 0; row < rows->rowCount(); row++) {
        const bool is_heading = rows->is_heading(row);
        const int needed = (is_heading && row > 0 ? line + HEADING_GAP : line) + (rows->line_of(row) == link_table_model::row_line::none ? 0 : LINE_ROOM);
        verticalHeader()->resizeSection(row, needed);
        height += needed;
        if (is_heading) {
            widest_heading = std::max(widest_heading, heading.horizontalAdvance(rows->index(row, 0).data().toString()) + 1);
            continue;
        }
        for (int column = 0; column < rows->columnCount(); column++) {
            const table_cell& cell = *rows->cell_at(rows->index(row, column));
            int& width = widths.at(static_cast<std::size_t>(column));
            width = std::max(width, width_of(cell) + gap);
            if (!cell.is_head() && cell.get_look() != table_cell::look::number) {
                only_numbers.at(static_cast<std::size_t>(column)) = false;
            }
            if (const int more = more_width(cell); more > 0) {
                int& icons = pictures.at(static_cast<std::size_t>(column));
                icons = std::max(icons, ICON_SIZE + more + LEAST_AFTER_ICONS);
            }
        }
    }
    order_rooms.assign(columns, 0);
    for (int row = 0; kind && row < rows->rowCount(); row++) {
        for (int column = 0; rows->is_head(row) && column < rows->columnCount(); column++) {
            const table_cell& cell = *rows->cell_at(rows->index(row, column));
            if (!cell.is_head() || cell.get_text().isEmpty()) {
                continue;
            }
            // before a head on the right it may stand in the gap of the column before it
            const int beside = cell.get_look() == table_cell::look::left_head ? ORDER_GAP : ORDER_GAP + LEAST_GAP - gap;
            const int text = cell.get_look() == table_cell::look::icon ? ICON_SIZE : fontMetrics().horizontalAdvance(cell.get_text()) + 1;
            order_rooms.at(static_cast<std::size_t>(column)) = std::max(0, text + beside + LARGE_ORDER_SIZE + gap - widths.at(static_cast<std::size_t>(column)));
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
        const bool goes_whole = missing > 0 && least == 0 && only_numbers.at(static_cast<std::size_t>(column));
        const int given = goes_whole ? width : std::clamp(missing, 0, std::max(0, width - std::max(least, pictures.at(static_cast<std::size_t>(column)))));
        width -= given;
        missing -= given;
    }
    if (rows->is_flat()) {
        const int given = std::clamp(missing, 0, std::max(0, shown.back() - LEAST_GROUP));
        shown.back() -= given;
    }
    return {gap - closer, shown};
}

int link_table::roomy_width() const {
    return std::accumulate(widths.begin(), widths.end(), 0) + std::accumulate(order_rooms.begin(), order_rooms.end(), 0);
}

void link_table::fit_columns() {
    auto [new_gap, shown] = fitted(viewport()->width());
    if (filling) {
        // the gap after the last column is out of the table
        shown.at(static_cast<std::size_t>(*filling)) += std::max(0, viewport()->width() + new_gap - std::accumulate(shown.begin(), shown.end(), 0));
    }
    shown_gap = new_gap;
    is_roomy = roomy_width() <= viewport()->width();
    for (int column = 0; column < rows->columnCount(); column++) {
        setColumnWidth(column, shown.at(static_cast<std::size_t>(column)) + (is_roomy ? order_rooms.at(static_cast<std::size_t>(column)) : 0));
    }
}

void link_table::set_condition(const int column) {
    giving = {{column + 1, 0}, {column, LEAST_NAME}, {0, LEAST_NAME}};
}

QSize link_table::sizeHint() const {
    return {roomy_width(), height()};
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

QModelIndex link_table::head_at(const QPoint& at) const {
    const QModelIndex index = indexAt(at);
    if (!index.isValid() || !is_sort_head(index.row())) {
        return {};
    }
    const QModelIndex head = head_over(index).first;
    return rows->cell_at(head)->is_head() && !rows->cell_at(head)->get_text().isEmpty() ? head : QModelIndex();
}

std::pair<QModelIndex, QModelIndex> link_table::head_over(const QModelIndex& index) const {
    const QHeaderView* header = horizontalHeader();
    const auto at = [&](const int place) { return index.siblingAtColumn(header->logicalIndex(place)); };
    const auto is_named = [&](const int place) { return !rows->cell_at(at(place))->get_text().isEmpty(); };
    int first = header->visualIndex(index.column());
    while (first > 0 && !is_named(first)) {
        first--;
    }
    int last = first;
    while (last + 1 < rows->columnCount() && !is_named(last + 1)) {
        last++;
    }
    return {at(first), at(last)};
}

QRect link_table::sign_place(const QModelIndex& index) const {
    const table_cell* cell = rows->cell_at(index);
    if (cell == nullptr || !cell->get_subject() || !findable.contains(*cell->get_subject())) {
        return {};
    }
    const QRect place = beside_line(visualRect(index), index.row());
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
    // the hand is for links
    viewport()->setCursor((index.isValid() && !rows->is_head(index.row())) || rows->get_told_sign().isValid() ? Qt::PointingHandCursor : Qt::ArrowCursor);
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
    const QModelIndex head = head_at(event->position().toPoint());
    hover(head.isValid() ? head : link_at(event->position().toPoint()));
}

void link_table::mousePressEvent(QMouseEvent* event) {
    event->setAccepted(event->button() == Qt::LeftButton);
}

void link_table::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) {
        return;
    }
    if (const QModelIndex index = head_at(event->position().toPoint()); index.isValid()) {
        const table_cell& head = *rows->cell_at(index);
        table_order wanted = order;
        // the largest number is wanted first, the names from A on
        wanted.click(head.get_text(), head.get_look() != table_cell::look::left_head, event->modifiers().testAnyFlags(Qt::ControlModifier | Qt::ShiftModifier));
        set_order(wanted);
        Q_EMIT order_chosen(wanted);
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
    // in the middle of a change of the columns they are not measured yet
    if (static_cast<int>(widths.size()) == rows->columnCount()) {
        fit_columns();
    }
    pin_head();
}

void link_table::moveEvent(QMoveEvent* event) {
    QTableView::moveEvent(event);
    pin_head();
}

void link_table::wheelEvent(QWheelEvent* event) {
    event->ignore();
}
