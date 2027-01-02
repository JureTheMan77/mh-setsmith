//
// The head of a long table on top of the panel while its own place is scrolled away
//

#ifndef SETSMITH_PINNED_HEAD_H
#define SETSMITH_PINNED_HEAD_H

#include <QWidget>

class link_table;

class pinned_head : public QWidget {
private:
    link_table* table;
    int row = 0;

protected:
    // the mouse does here what it does over the row
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

public:
    // over the rows of the table, which owns it
    explicit pinned_head(link_table* table);

    // where the panel begins in the table, hidden while the row is in sight or the table is over
    void place(int head_row, int top);
};

#endif //SETSMITH_PINNED_HEAD_H
