//
// What the shops of the village and the guild sell.
//

#ifndef MHFU_ASS_DB_SHOP_READER_H
#define MHFU_ASS_DB_SHOP_READER_H

#include <vector>

#include "loaded_module.h"
#include "progress_reader.h"
#include "unlock.h"

namespace game {
    enum class shop { village, guild, traveller, points };

    struct shop_item {
        shop seller;
        int item_index;
        int price; // in Pokke Points for points, zenny otherwise
        int least_price; // lower where some offers are at half the price
        unlock after;
        bool sometimes; // not in every offer
    };

    // in the order of the last stock, runtime_error when a later one has lost an item
    [[nodiscard]] std::vector<shop_item> read_shops(const loaded_module& eboot, const loaded_module& lobby, const progress_reader& progress);
}

#endif //MHFU_ASS_DB_SHOP_READER_H
