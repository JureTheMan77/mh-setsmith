//
// What the Veggie Elder of a zone gives for the items of the hunter.
//

#ifndef MHFU_ASS_DB_VEGGIE_READER_H
#define MHFU_ASS_DB_VEGGIE_READER_H

#include <vector>

#include "chance_list.h"
#include "loaded_module.h"

namespace game {
    struct veggie_trade {
        int map;
        int given; // he takes the first one of his list the hunter has
        int first;
        int second; // one time in five, always with Felyne Negotiations
    };

    [[nodiscard]] std::vector<veggie_trade> read_veggie_trades(const loaded_module& task, int item_count);

    // what he gives to a hunter with nothing for him, the same in every zone
    [[nodiscard]] chance_list read_veggie_gifts(const loaded_module& task, int item_count);
}

#endif //MHFU_ASS_DB_VEGGIE_READER_H
