//
// A table in the reference: as high as its rows, on the ground of the window, a click on a link opens it
//

#ifndef SETSMITH_LINK_TABLE_H
#define SETSMITH_LINK_TABLE_H

#include <memory>
#include <vector>

#include <QPersistentModelIndex>
#include <QTableView>

#include "link_table_model.h"

class link_table : public QTableView {
    Q_OBJECT

private:
    link_table_model* rows = nullptr;
    std::vector<int> widths; // what every column needs
    QPersistentModelIndex hovered;
    int gap = COLUMN_GAP;

    // the link right under the point
    [[nodiscard]] QModelIndex link_at(const QPoint& at) const;
    void hover(const QModelIndex& index);
    void measure();
    // the first column gives way in a narrow panel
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

    link_table(std::shared_ptr<const reference_data> data, int columns, QWidget* parent);

    void add_row(std::vector<table_cell> cells);
    void add_heading(const QString& text);

    // before finish
    void set_gap(const int new_gap) {
        gap = new_gap;
    }

    [[nodiscard]] int get_gap() const {
        return gap;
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
