//
// The rows of a table in the reference: cells, or a heading over all of the columns, in the order the user wants
//

#ifndef SETSMITH_LINK_TABLE_MODEL_H
#define SETSMITH_LINK_TABLE_MODEL_H

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <QAbstractTableModel>
#include <QPersistentModelIndex>

#include "reference_data.h"
#include "table_cell.h"
#include "table_order.h"
#include "thing_look.h"

class link_table_model : public QAbstractTableModel {
    Q_OBJECT

public:
    // one that is sorted, one that belongs to the row above it, one that stays where it is, the head of the table, a heading of one cell
    enum class row_kind { own, more, fixed, head, heading };
    // a line over all of the columns; the faint one is between the groups of a table
    enum class row_line { none, below, faint_above };

private:
    struct table_row {
        std::vector<table_cell> cells;
        row_kind kind;
        QString group; // of a heading, for the column of the groups
        row_line line = row_line::none;
    };

    [[nodiscard]] const table_row& row_at(int row) const;
    [[nodiscard]] std::vector<std::size_t> sorted_rows(const std::vector<std::pair<std::size_t, bool>>& by, bool without_headings) const;
    // the columns of the order the table has, by their number
    [[nodiscard]] std::vector<std::pair<std::size_t, bool>> columns_of(const table_order& order) const;

    std::shared_ptr<const reference_data> source;
    int columns;
    std::vector<table_row> rows; // as they came
    std::vector<std::size_t> shown; // the rows from the top down
    QString group_name; // the head of the column of the groups, empty for headings that stay
    bool sorts = false; // a click on the head sorts
    bool is_grouped = false; // the cells have that column at their end
    bool flat = false; // without the headings, the column tells the group
    std::function<bool(const QModelIndex& index)> is_cut;
    mutable std::map<user_data::reference_subject, thing_look> looks;
    mutable std::map<user_data::reference_subject, std::vector<thing_look>> more_looks;
    QPersistentModelIndex told_sign; // the cell whose sign is under the mouse
    QString sign_tip;

public:
    // columns are at least 2
    link_table_model(std::shared_ptr<const reference_data> source, int columns, QObject* parent);

    // invalid_argument for another number of cells
    void add_row(std::vector<table_cell> cells, row_kind kind = row_kind::own);
    // the group is the heading as the column of the groups tells it
    void add_heading(const QString& text, const QString& group);

    // of the last row, a head has its own
    void set_line(row_line line);
    [[nodiscard]] row_line line_of(int row) const;

    void set_sorts() {
        sorts = true;
    }

    // whether two rows between the same headings could change places
    [[nodiscard]] bool has_order() const;
    void drop_head();

    // a table that is not grouped has a column with this head in place of its headings, the last one
    void set_group_name(const QString& name) {
        group_name = name;
    }

    // after the last row
    void add_groups();

    // whether it has the column for that
    [[nodiscard]] bool can_be_flat() const {
        return is_grouped;
    }

    [[nodiscard]] bool is_flat() const {
        return flat;
    }

    // the rows between two headings among themselves, all of them without the headings; empty cells last, nothing without a head
    // true when the headings or the columns changed
    bool sort(const table_order& order);

    // the place of a column in the order and which way it goes, for a cell of the head
    [[nodiscard]] std::optional<std::pair<int, bool>> sorted_by(const QModelIndex& index, const table_order& order) const;

    // the columns of the order the table has
    [[nodiscard]] std::size_t count_sorted(const table_order& order) const {
        return columns_of(order).size();
    }

    // tells whether the view has no room for all of a cell, its text is the tip then
    void set_is_cut(std::function<bool(const QModelIndex& index)> new_is_cut) {
        is_cut = std::move(new_is_cut);
    }

    // while the mouse is on the sign the cell tells of it, not of the thing
    void tell_sign(const QModelIndex& index, const QString& tip) {
        told_sign = index;
        sign_tip = tip;
    }

    [[nodiscard]] const QPersistentModelIndex& get_told_sign() const {
        return told_sign;
    }

    [[nodiscard]] bool is_heading(int row) const;
    [[nodiscard]] bool is_head(int row) const;
    // nothing for a cell a heading covers
    [[nodiscard]] const table_cell* cell_at(const QModelIndex& index) const;
    [[nodiscard]] const thing_look& look_at(const user_data::reference_subject& subject) const;
    // the icons after the name of a quest that wants several monsters
    [[nodiscard]] const std::vector<thing_look>& more_looks_at(const user_data::reference_subject& subject) const;
    // in front of the text
    [[nodiscard]] bool has_icon(const table_cell& cell) const;

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] int columnCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
};

#endif //SETSMITH_LINK_TABLE_MODEL_H
