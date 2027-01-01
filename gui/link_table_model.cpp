#include "link_table_model.h"

#include <algorithm>
#include <numeric>
#include <stdexcept>
#include <utility>

#include <QCollator>

#include "reference_thing.h"

namespace {
    // below 0 for the one that comes first, an empty cell is always last
    int compare(const table_cell& one, const table_cell& other, const bool descending, const QCollator& names) {
        const auto group = [](const table_cell& cell) { return cell.get_order() ? 0 : cell.get_text().isEmpty() ? 2 : 1; };
        if (group(one) != group(other)) {
            return group(one) - group(other);
        }
        int out = 0;
        if (one.get_order()) {
            out = *one.get_order() < *other.get_order() ? -1 : *other.get_order() < *one.get_order() ? 1 : 0;
        }
        else {
            out = names.compare(one.get_text(), other.get_text());
        }
        return descending ? -out : out;
    }
}

link_table_model::link_table_model(std::shared_ptr<const reference_data> source, const int columns, QObject* parent)
    : QAbstractTableModel(parent), source(std::move(source)), columns(columns) {
}

void link_table_model::add_row(std::vector<table_cell> cells, const row_kind kind) {
    if (static_cast<int>(cells.size()) != columns) {
        throw std::invalid_argument("a row with another number of cells");
    }
    beginInsertRows({}, rowCount(), rowCount());
    shown.push_back(rows.size());
    rows.push_back({std::move(cells), kind, {}, kind == row_kind::head ? row_line::below : row_line::none});
    endInsertRows();
}

void link_table_model::add_heading(const QString& text, const QString& group) {
    beginInsertRows({}, rowCount(), rowCount());
    shown.push_back(rows.size());
    rows.push_back({{table_cell::plain(text)}, row_kind::heading, group, row_line::none});
    endInsertRows();
}

void link_table_model::set_line(const row_line line) {
    rows.back().line = line;
}

link_table_model::row_line link_table_model::line_of(const int row) const {
    return row_at(row).line;
}

bool link_table_model::is_heading(const int row) const {
    return row_at(row).kind == row_kind::heading;
}

bool link_table_model::is_head(const int row) const {
    return row_at(row).kind == row_kind::head;
}

const link_table_model::table_row& link_table_model::row_at(const int row) const {
    return rows.at(shown.at(static_cast<std::size_t>(row)));
}

std::vector<std::pair<std::size_t, bool>> link_table_model::columns_of(const table_order& order) const {
    std::vector<std::pair<std::size_t, bool>> out;
    const auto head = std::ranges::find(rows, row_kind::head, &table_row::kind);
    if (head == rows.end()) {
        return out;
    }
    for (const sort_key& key : order.get_keys()) {
        const auto found = std::ranges::find_if(head->cells, [&key](const table_cell& cell) { return cell.is_head() && cell.get_text() == key.column; });
        if (found != head->cells.end()) {
            out.emplace_back(static_cast<std::size_t>(found - head->cells.begin()), key.descending);
        }
    }
    return out;
}

std::optional<std::pair<int, bool>> link_table_model::sorted_by(const QModelIndex& index, const table_order& order) const {
    const std::vector<std::pair<std::size_t, bool>> columns = columns_of(order);
    const auto found = std::ranges::find(columns, static_cast<std::size_t>(index.column()), &std::pair<std::size_t, bool>::first);
    return found != columns.end() ? std::optional(std::pair(static_cast<int>(found - columns.begin()) + 1, found->second)) : std::nullopt;
}

bool link_table_model::has_order() const {
    int together = 0;
    for (const table_row& row : rows) {
        together = row.kind == row_kind::own ? together + 1 : row.kind == row_kind::more ? together : 0;
        if (together > 1) {
            return true;
        }
    }
    return false;
}

void link_table_model::drop_head() {
    const auto head = std::ranges::find(rows, row_kind::head, &table_row::kind);
    if (head == rows.end()) {
        return;
    }
    beginResetModel();
    rows.erase(head);
    shown.pop_back();
    std::iota(shown.begin(), shown.end(), std::size_t{0});
    endResetModel();
}

void link_table_model::add_groups() {
    const auto head = std::ranges::find(rows, row_kind::head, &table_row::kind);
    // a heading over the head is the title
    if (is_grouped || group_name.isEmpty() || head == rows.end() || std::ranges::count(head, rows.end(), row_kind::heading, &table_row::kind) < 2) {
        return;
    }
    is_grouped = true;
    head->cells.push_back(table_cell::left_head(group_name));
    int number = 0;
    QString group;
    for (table_row& row : std::ranges::subrange(head + 1, rows.end())) {
        if (row.kind == row_kind::heading) {
            group = row.group;
            number++;
        }
        else {
            row.cells.push_back(row.kind == row_kind::more ? table_cell::quiet({}) : table_cell::quiet(group).with_order(number));
        }
    }
}

std::vector<std::size_t> link_table_model::sorted_rows(const std::vector<std::pair<std::size_t, bool>>& by, const bool without_headings) const {
    QCollator names;
    names.setCaseSensitivity(Qt::CaseInsensitive);
    const auto comes_first = [&](const std::vector<std::size_t>& one, const std::vector<std::size_t>& other) {
        for (const auto& [column, descending] : by) {
            if (const int way = compare(rows[one.front()].cells[column], rows[other.front()].cells[column], descending, names); way != 0) {
                return way < 0;
            }
        }
        return false;
    };
    std::vector<std::size_t> out;
    std::vector<std::vector<std::size_t>> blocks; // a row with those that belong to it
    const auto put = [&] {
        std::ranges::stable_sort(blocks, comes_first);
        for (const std::vector<std::size_t>& block : blocks) {
            out.insert(out.end(), block.begin(), block.end());
        }
        blocks.clear();
    };
    std::vector<std::size_t> last;
    for (std::size_t row = 0; row < rows.size(); row++) {
        const row_kind kind = rows[row].kind;
        if (kind == row_kind::own) {
            blocks.push_back({row});
        }
        else if (kind == row_kind::more && !blocks.empty()) {
            blocks.back().push_back(row);
        }
        else if (without_headings && kind == row_kind::fixed) {
            last.push_back(row);
        }
        else if (!without_headings || kind != row_kind::heading) {
            put();
            out.push_back(row);
        }
    }
    put();
    out.insert(out.end(), last.begin(), last.end());
    return out;
}

bool link_table_model::sort(const table_order& order) {
    if (rows.empty()) {
        return false;
    }
    const std::vector<std::pair<std::size_t, bool>> by = columns_of(order);
    const bool new_flat = is_grouped && !order.is_grouped();
    std::vector<std::size_t> sorted = sorted_rows(by, new_flat);
    if (new_flat != flat) {
        beginResetModel();
        flat = new_flat;
        shown = std::move(sorted);
        endResetModel();
        return true;
    }
    shown = std::move(sorted);
    // the headings stay, so does the height of every row
    Q_EMIT dataChanged(index(0, 0), index(rowCount() - 1, columnCount() - 1));
    return false;
}

const table_cell* link_table_model::cell_at(const QModelIndex& index) const {
    if (!index.isValid()) {
        return nullptr;
    }
    const std::vector<table_cell>& cells = row_at(index.row()).cells;
    return index.column() < static_cast<int>(cells.size()) ? &cells.at(static_cast<std::size_t>(index.column())) : nullptr;
}

const thing_look& link_table_model::look_at(const user_data::reference_subject& subject) const {
    const auto kept = looks.find(subject);
    return kept != looks.end() ? kept->second : looks.emplace(subject, look_of(*source, subject)).first->second;
}

const std::vector<thing_look>& link_table_model::more_looks_at(const user_data::reference_subject& subject) const {
    const auto kept = more_looks.find(subject);
    return kept != more_looks.end() ? kept->second : more_looks.emplace(subject, more_targets_of(*source, subject)).first->second;
}

bool link_table_model::has_icon(const table_cell& cell) const {
    return cell.get_subject() ? look_at(*cell.get_subject()).has_icon() : !cell.get_mark().isNull();
}

int link_table_model::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(shown.size());
}

int link_table_model::columnCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : columns + (flat ? 1 : 0);
}

QVariant link_table_model::data(const QModelIndex& index, const int role) const {
    const table_cell* cell = cell_at(index);
    if (cell == nullptr) {
        return {};
    }
    if (role == Qt::DisplayRole) {
        return cell->get_text();
    }
    if (told_sign.isValid() && told_sign == index && (role == Qt::ToolTipRole || role == GEAR_ROLE)) {
        return role == Qt::ToolTipRole ? QVariant(sign_tip) : QVariant();
    }
    if (role == Qt::ToolTipRole && sorts && is_head(index.row()) && cell->is_head()) {
        return cell->get_look() == table_cell::look::icon ? cell->get_text() + u'\n' + qtTrId("table.sort") : qtTrId("table.sort");
    }
    if (role == Qt::ToolTipRole && cell->get_look() == table_cell::look::icon) {
        return cell->get_text();
    }
    if (role == Qt::ToolTipRole && !cell->get_tip().isEmpty()) {
        return cell->get_tip();
    }
    if (role == Qt::ToolTipRole && is_cut) {
        // a note after it may be gone
        const QModelIndex next = index.siblingAtColumn(index.column() + 1);
        const table_cell* gone = cell_at(next);
        if (gone != nullptr && next.column() < columns && !gone->get_text().isEmpty() && gone->get_look() == table_cell::look::quiet && is_cut(next)) {
            return cell->get_text().isEmpty() ? gone->get_text() : cell->get_text() + QStringLiteral(" (%1)").arg(gone->get_text());
        }
        return is_cut(index) ? QVariant(cell->get_text()) : QVariant();
    }
    if (role == GEAR_ROLE && cell->get_subject()) {
        const std::optional<shown_thing> thing = thing_of(*cell->get_subject());
        return thing ? QVariant::fromValue(*thing) : QVariant();
    }
    return {};
}
