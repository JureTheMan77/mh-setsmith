//
// The rows of a table in the reference: cells, or a heading over all of the columns
//

#ifndef SETSMITH_LINK_TABLE_MODEL_H
#define SETSMITH_LINK_TABLE_MODEL_H

#include <functional>
#include <map>
#include <memory>
#include <utility>
#include <vector>

#include <QAbstractTableModel>
#include <QPersistentModelIndex>

#include "reference_data.h"
#include "table_cell.h"
#include "thing_look.h"

class link_table_model : public QAbstractTableModel {
    Q_OBJECT

private:
    // a heading is a row of one cell
    using table_row = std::vector<table_cell>;

    std::shared_ptr<const reference_data> source;
    int columns;
    std::vector<table_row> rows;
    std::function<bool(const QModelIndex& index)> is_cut;
    mutable std::map<user_data::reference_subject, thing_look> looks;
    mutable std::map<user_data::reference_subject, std::vector<thing_look>> more_looks;
    QPersistentModelIndex told_sign; // the cell whose sign is under the mouse
    QString sign_tip;

public:
    // columns are at least 2
    link_table_model(std::shared_ptr<const reference_data> source, int columns, QObject* parent);

    // invalid_argument for another number of cells
    void add_row(std::vector<table_cell> cells);
    void add_heading(const QString& text);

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
