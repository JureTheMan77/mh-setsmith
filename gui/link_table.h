//
// A table in the reference: as high as its rows, on the ground of the window, a click on a link opens it
//

#ifndef SETSMITH_LINK_TABLE_H
#define SETSMITH_LINK_TABLE_H

#include <memory>
#include <utility>
#include <vector>

#include <QPersistentModelIndex>
#include <QTableView>

#include "link_table_model.h"

class link_table : public QTableView {
    Q_OBJECT

private:
    static constexpr int LEAST_GAP = 6;

    link_table_model* rows = nullptr;
    std::vector<int> widths; // what every column needs, with the gap after it
    QPersistentModelIndex hovered;
    int gap = COLUMN_GAP;
    int shown_gap = COLUMN_GAP; // a narrow panel takes from the gaps first
    // the columns that give way in a narrow panel and how much of them stays, one after the other
    std::vector<std::pair<int, int>> giving{{0, LEAST_NAME}};

    // the link right under the point
    [[nodiscard]] QModelIndex link_at(const QPoint& at) const;
    void hover(const QModelIndex& index);
    void measure();
    // without the gap after it
    [[nodiscard]] int width_of(const table_cell& cell) const;
    // the gap and the columns for so much room, wider where they give no more
    [[nodiscard]] std::pair<int, std::vector<int>> fitted(int room) const;
    void fit_columns();

protected:
    void changeEvent(QEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    // it has nothing to scroll, the panel does
    void wheelEvent(QWheelEvent* event) override;

public:
    static constexpr int ICON_SIZE = 16;
    static constexpr int ICON_GAP = 5;
    static constexpr int COLUMN_GAP = 16; // after the text of a cell
    static constexpr int SMALL_GAP = 9; // in a table of many numbers
    static constexpr int LEAST_NAME = 70; // of a name in a narrow panel

    link_table(std::shared_ptr<const reference_data> data, int columns, QWidget* parent);

    void add_row(std::vector<table_cell> cells);
    void add_heading(const QString& text);

    // before finish
    void set_gap(const int new_gap) {
        gap = new_gap;
        shown_gap = new_gap;
    }

    // before finish; the columns that give way in a narrow panel and how much of them stays, the first one first
    void set_giving(std::vector<std::pair<int, int>> columns) {
        giving = std::move(columns);
    }

    // before finish; the column with a quest and the place of the quest after it give way before the names
    void set_condition(int column);

    [[nodiscard]] int get_gap() const {
        return shown_gap;
    }

    // after the last row
    void finish();

    [[nodiscard]] const link_table_model& get_rows() const {
        return *rows;
    }

    [[nodiscard]] bool is_hovered(const QModelIndex& index) const {
        return hovered == index;
    }

    [[nodiscard]] QFont heading_font() const;

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

Q_SIGNALS:
    void link_clicked(const user_data::reference_subject& subject);
};

#endif //SETSMITH_LINK_TABLE_H
