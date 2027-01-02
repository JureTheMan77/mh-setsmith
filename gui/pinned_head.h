//
// The head of a long table on top of the panel while its own place is scrolled away, with the heading of the rows under it
//

#ifndef SETSMITH_PINNED_HEAD_H
#define SETSMITH_PINNED_HEAD_H

#include <optional>

#include <QWidget>

class link_table;

class pinned_head : public QWidget {
private:
    link_table* table;
    int row = 0;
    std::optional<int> heading; // none before the first one and in a table without them
    int pushed = 0; // how far the next heading has moved this one up

    // the text of a heading begins here in the table, over it is a gap
    [[nodiscard]] int text_top(int heading_row) const;
    void find_heading(int under);

protected:
    // the mouse does here what it does over the rows
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

public:
    // over the rows of the table, which owns it
    explicit pinned_head(link_table* table);

    // where the panel begins in the table, hidden while the row is in sight or the table is over
    void place(int head_row, int top);

    // the heading it shows, empty without one
    [[nodiscard]] QString told_group() const;
};

#endif //SETSMITH_PINNED_HEAD_H
