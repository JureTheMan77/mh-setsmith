//
// Tables of one shape beside each other, all of one width, in as many columns as there is room for
//

#ifndef SETSMITH_EVEN_BLOCKS_H
#define SETSMITH_EVEN_BLOCKS_H

#include <vector>

#include <QGridLayout>

class link_table;

class even_blocks {
private:
    QGridLayout* grid;
    std::vector<link_table*> blocks;

public:
    static constexpr int MOST_COLUMNS = 3;

    // at the end of the layout, which owns it
    explicit even_blocks(QBoxLayout* to);

    // after its last row
    void add(link_table* block);

    void fit(int room);
};

#endif //SETSMITH_EVEN_BLOCKS_H
