//
// The columns a table is sorted by, the first one first, and whether its rows stand under their headings
//

#ifndef SETSMITH_TABLE_ORDER_H
#define SETSMITH_TABLE_ORDER_H

#include <vector>

#include "sort_key.h"

class table_order {
private:
    std::vector<sort_key> keys;
    bool grouped = true;

public:
    // a click on the head of a column: this way, the other way, out again; a further one comes after the others, otherwise it is alone
    void click(const QString& column, bool descending_first, bool further);

    // empty for the order of the game
    [[nodiscard]] const std::vector<sort_key>& get_keys() const {
        return keys;
    }

    [[nodiscard]] bool is_grouped() const {
        return grouped;
    }

    void set_grouped(const bool new_grouped) {
        grouped = new_grouped;
    }
};

#endif //SETSMITH_TABLE_ORDER_H
