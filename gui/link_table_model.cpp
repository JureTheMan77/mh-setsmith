#include "link_table_model.h"

#include <stdexcept>
#include <utility>

#include "reference_thing.h"

link_table_model::link_table_model(std::shared_ptr<const reference_data> source, const int columns, QObject* parent)
    : QAbstractTableModel(parent), source(std::move(source)), columns(columns) {
}

void link_table_model::add_row(std::vector<table_cell> cells) {
    if (static_cast<int>(cells.size()) != columns) {
        throw std::invalid_argument("a row with another number of cells");
    }
    beginInsertRows({}, rowCount(), rowCount());
    rows.push_back(std::move(cells));
    endInsertRows();
}

void link_table_model::add_heading(const QString& text) {
    beginInsertRows({}, rowCount(), rowCount());
    rows.push_back({table_cell::plain(text)});
    endInsertRows();
}

bool link_table_model::is_heading(const int row) const {
    return rows.at(static_cast<std::size_t>(row)).size() == 1;
}

const table_cell* link_table_model::cell_at(const QModelIndex& index) const {
    if (!index.isValid()) {
        return nullptr;
    }
    const table_row& row = rows.at(static_cast<std::size_t>(index.row()));
    return index.column() < static_cast<int>(row.size()) ? &row.at(static_cast<std::size_t>(index.column())) : nullptr;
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
    return parent.isValid() ? 0 : static_cast<int>(rows.size());
}

int link_table_model::columnCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : columns;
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
        if (gone != nullptr && !gone->get_text().isEmpty() && gone->get_look() == table_cell::look::quiet && is_cut(next)) {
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
