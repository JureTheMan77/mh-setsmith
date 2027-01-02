//
// A table in the reference: as high as its rows, on the ground of the window, a click on a link opens it
//

#ifndef SETSMITH_LINK_TABLE_H
#define SETSMITH_LINK_TABLE_H

#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include <QPersistentModelIndex>
#include <QTableView>

#include "link_table_model.h"
#include "table_kind.h"

class pinned_head;

class link_table : public QTableView {
    Q_OBJECT

private:
    static constexpr int LEAST_GAP = 6;

    link_table_model* rows = nullptr;
    pinned_head* pinned;
    std::optional<table_kind> kind; // of one that can be sorted
    table_order order;
    bool needs_head = true;
    std::vector<int> widths; // what every column needs, with the gap after it
    std::vector<int> order_rooms; // what the large sign of the order needs over that
    bool is_roomy = true; // the large signs have their room
    std::vector<int> pictures; // what the icons of every column need, they are never cut
    std::vector<bool> only_numbers; // the columns of numbers, which are whole or gone
    QPersistentModelIndex hovered;
    std::set<user_data::reference_subject> findable; // with a sign after their names
    std::set<user_data::reference_subject> sought;
    std::optional<int> filling; // the column that takes the room that is left
    int gap = COLUMN_GAP;
    int shown_gap = COLUMN_GAP; // a narrow panel takes from the gaps first
    // the columns that give way in a narrow panel and how much of them stays, one after the other
    std::vector<std::pair<int, int>> giving{{0, LEAST_NAME}};

    // the link right under the point
    [[nodiscard]] QModelIndex link_at(const QPoint& at) const;
    // the link whose sign is under the point
    [[nodiscard]] QModelIndex sign_at(const QPoint& at) const;
    // the head of a column under the point
    [[nodiscard]] QModelIndex head_at(const QPoint& at) const;
    void hover(const QModelIndex& index);
    // the sign under the mouse has a tip of its own
    void tell_sign(const QModelIndex& index);
    void measure();
    void sort_rows();
    // the headings over all of the columns, the column of the groups after the first one
    void set_spans();
    // without the gap after it
    [[nodiscard]] int width_of(const table_cell& cell) const;
    // of the icons after the name, with the gaps before them
    [[nodiscard]] int more_width(const table_cell& cell) const;
    // with the room for the large signs of the order
    [[nodiscard]] int roomy_width() const;
    // the gap and the columns for so much room, wider where they give no more
    [[nodiscard]] std::pair<int, std::vector<int>> fitted(int room) const;
    void fit_columns();

protected:
    void changeEvent(QEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void moveEvent(QMoveEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    // it has nothing to scroll, the panel does
    void wheelEvent(QWheelEvent* event) override;

public:
    static constexpr int ICON_SIZE = 16;
    static constexpr int ICON_GAP = 5;
    static constexpr int SIGN_SIZE = 12; // of the sign after a name
    static constexpr int SIGN_GAP = 6;
    static constexpr int ORDER_SIZE = 6; // of the sign of the order at the head of a column
    static constexpr int LARGE_ORDER_SIZE = 17; // with the number beside the arrow
    static constexpr int ORDER_GAP = 3; // after the head of names
    static constexpr int TIGHT_ORDER_GAP = 1; // before a head on the right
    static constexpr int COLUMN_GAP = 16; // after the text of a cell
    static constexpr int SMALL_GAP = 9; // in a table of many numbers
    static constexpr int LEAST_NAME = 70; // of a name in a narrow panel

    link_table(std::shared_ptr<const reference_data> data, int columns, QWidget* parent);

    void add_row(std::vector<table_cell> cells, link_table_model::row_kind row_kind = link_table_model::row_kind::own);
    // a click on a cell of it sorts the table; one that tells nothing else goes when there is nothing to sort
    void add_head(table_kind new_kind, std::vector<table_cell> cells, bool tells_more);
    void add_heading(const QString& text, const QString& group = {});
    // before finish; without the groups a column with this head tells what the headings told
    void set_group_name(const QString& name) {
        rows->set_group_name(name);
    }

    // before finish
    void set_gap(const int new_gap) {
        gap = new_gap;
        shown_gap = new_gap;
    }

    // before finish; the columns that give way in a narrow panel and how much of them stays, the first one first;
    // numbers that may go do so at once
    void set_giving(std::vector<std::pair<int, int>> columns) {
        giving = std::move(columns);
    }

    // before finish; the table is as wide as it may be, this column takes what is left
    void set_filling(const int column) {
        filling = column;
    }

    // a line under the last row or faintly above it
    void set_line(const link_table_model::row_line line) {
        rows->set_line(line);
    }

    // before finish; the column with a quest and the place of the quest after it give way before the names
    void set_condition(int column);

    // before finish; a sign after these names looks for them or, for the sought ones, stops
    void set_finding(std::set<user_data::reference_subject> new_findable, std::set<user_data::reference_subject> new_sought) {
        findable = std::move(new_findable);
        sought = std::move(new_sought);
    }

    void set_order(const table_order& new_order);

    // nothing for a table that is not sorted
    [[nodiscard]] const std::optional<table_kind>& get_kind() const {
        return kind;
    }

    // of a cell of the head: the place of the column in the order from 1 on and whether it goes down
    [[nodiscard]] std::optional<std::pair<int, bool>> sorted_by(const QModelIndex& index) const {
        return rows->sorted_by(index, order);
    }

    // whether the signs of the order are the large ones
    [[nodiscard]] bool has_large_signs() const {
        return is_roomy;
    }

    [[nodiscard]] bool is_sorted_by_more() const {
        return rows->count_sorted(order) > 1;
    }

    // where the sign is, empty for a cell without one
    [[nodiscard]] QRect sign_place(const QModelIndex& index) const;

    // what shows a part of the table and scrolls it, itself without one
    [[nodiscard]] const QWidget* panel() const;
    // the head of the columns stays in sight, after every scroll
    void pin_head();

    // the part of a cell for its text and icons, the line of the row has the rest
    [[nodiscard]] QRect beside_line(const QRect& place, int row) const;

    // of a link, all in front of its name
    [[nodiscard]] std::vector<QRect> icon_places(const QModelIndex& index) const;

    [[nodiscard]] bool is_sought(const user_data::reference_subject& subject) const {
        return sought.contains(subject);
    }

    [[nodiscard]] int get_gap() const {
        return shown_gap;
    }

    // after the last row
    void finish();

    [[nodiscard]] const link_table_model& get_rows() const {
        return *rows;
    }

    // whether the row is the head of a table that can be sorted
    [[nodiscard]] bool is_sort_head(const int row) const {
        return kind && rows->is_head(row);
    }

    // the columns without a name belong to the head before them: that head and the last one of its columns
    [[nodiscard]] std::pair<QModelIndex, QModelIndex> head_over(const QModelIndex& index) const;

    [[nodiscard]] bool is_hovered(const QModelIndex& index) const {
        return hovered == index;
    }

    [[nodiscard]] QFont heading_font() const;

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

Q_SIGNALS:
    void link_clicked(const user_data::reference_subject& subject);
    void find_clicked(const user_data::reference_subject& subject);
    void order_chosen(const table_order& order);
};

#endif //SETSMITH_LINK_TABLE_H
