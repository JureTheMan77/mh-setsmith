#include "table_order.h"

#include <algorithm>

void table_order::click(const QString& column, const bool descending_first, const bool further) {
    if (!further) {
        std::erase_if(keys, [&, several = keys.size() > 1](const sort_key& one) { return several || one.column != column; });
    }
    const auto found = std::ranges::find(keys, column, &sort_key::column);
    if (found == keys.end()) {
        keys.push_back({column, descending_first});
    }
    else if (found->descending == descending_first) {
        found->descending = !descending_first;
    }
    else {
        keys.erase(found);
    }
}
