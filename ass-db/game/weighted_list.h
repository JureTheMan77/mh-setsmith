//
// The lists the farm and Trenya draw from: items up to an empty one, each with weights in percent.
//

#ifndef MHFU_ASS_DB_WEIGHTED_LIST_H
#define MHFU_ASS_DB_WEIGHTED_LIST_H

#include <cstdint>
#include <string>
#include <vector>

#include "loaded_module.h"

namespace game {
    struct weighted_item {
        int item_index;
        int amount;
        std::vector<int> weights; // one for each way to draw
    };

    // where a record has what, the item is always first
    struct weighted_layout {
        std::uint32_t amount;
        std::vector<std::uint32_t> weights;
        std::uint32_t length;
    };

    // runtime_error that names what when the sum is another one
    void check_sum(int sum, int expected, const std::string& what);

    // runtime_error when the weights of one way do not add up to 100 or the game has no such item
    [[nodiscard]] std::vector<weighted_item> read_weighted(const loaded_module& module, std::uint32_t list, const weighted_layout& layout, int item_count);
}

#endif //MHFU_ASS_DB_WEIGHTED_LIST_H
