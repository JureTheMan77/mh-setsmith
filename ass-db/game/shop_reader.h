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
    enum class shop { village, guild, points };

    struct shop_item {
        shop seller;
        int item_index;
        int price; // in Pokke Points for points, zenny otherwise
        unlock after;
    };

    // Of the Peddling Granny, who has another offer after every quest. The offer 0 comes only with the downloaded extras.
    struct offered_item {
        int offer;
        int item_index;
        int price;
    };

    // in the order of the last stock, runtime_error when a later one has lost an item
    [[nodiscard]] std::vector<shop_item> read_shops(const loaded_module& eboot, const loaded_module& lobby, const progress_reader& progress);

    [[nodiscard]] std::vector<offered_item> read_offers(const loaded_module& eboot, const loaded_module& lobby);
}

#endif //MHFU_ASS_DB_SHOP_READER_H
