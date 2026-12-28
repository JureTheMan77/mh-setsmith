#include "weapon_filter.h"

#include <algorithm>
#include <compare>
#include <string>

#include "search_session/weapon_words.h"
#include "weapon_table_model.h"

weapon_filter::weapon_filter(weapon_table_model* table, QObject* parent) : QSortFilterProxyModel(parent), table(table) {
    setSourceModel(table);
}

bool weapon_filter::filterAcceptsRow(const int row, const QModelIndex&) const {
    if (table->kind_at(row)) {
        return true;
    }
    const weapon_table_model::entry& one = table->entry_at(row);
    if (only_owned && !one.is_owned()) {
        return false;
    }
    if (rank && *rank != user_data::rank_of_weapon(table->rarity_of(one))) {
        return false;
    }
    if (attribute && !std::ranges::contains(one.get_values().get_with_skills().get_attributes(), *attribute, &user_data::attribute_value::get_kind)) {
        return false;
    }
    return name.isEmpty() || QString::fromStdString(one.get_weapon().get_name()).contains(name, Qt::CaseInsensitive);
}

bool weapon_filter::lessThan(const QModelIndex& left, const QModelIndex& right) const {
    if (table->kind_at(left.row()) || table->kind_at(right.row())) {
        // their rows come first in the model
        return sortOrder() == Qt::AscendingOrder ? left.row() < right.row() : right.row() < left.row();
    }
    const std::strong_ordering order = table->compare(left.column(), left.row(), right.row());
    if (order != std::strong_ordering::equal) {
        return order == std::strong_ordering::less;
    }
    const std::string& of_left = table->entry_at(left.row()).get_weapon().get_name();
    const std::string& of_right = table->entry_at(right.row()).get_weapon().get_name();
    return sortOrder() == Qt::AscendingOrder ? of_left < of_right : of_right < of_left;
}

void weapon_filter::set_name(const QString& text) {
    beginFilterChange();
    name = text.trimmed();
    endFilterChange(Direction::Rows);
}

void weapon_filter::set_attribute(const std::optional<user_data::weapon_attribute> wanted) {
    beginFilterChange();
    attribute = wanted;
    endFilterChange(Direction::Rows);
}

void weapon_filter::set_rank(const std::optional<user_data::hunt_rank> wanted) {
    beginFilterChange();
    rank = wanted;
    endFilterChange(Direction::Rows);
}

void weapon_filter::set_only_owned(const bool only) {
    beginFilterChange();
    only_owned = only;
    endFilterChange(Direction::Rows);
}
