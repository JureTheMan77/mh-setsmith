//
// The numbers the game keeps about an item.
//

#ifndef MHFU_ASS_DB_ITEM_RECORD_H
#define MHFU_ASS_DB_ITEM_RECORD_H

#include "loaded_module.h"

namespace game {
    struct item_record {
        int rarity = 1;
        int carry = 0; // how many the hunter has with them at most
        int price = 0; // 0 when nobody sells it
        int sell_price = 0;
        int pokke_points = 0; // for one brought back from a quest, 0 when it gives none

        bool operator==(const item_record&) const = default;
    };

    [[nodiscard]] item_record read_item_record(const loaded_module& eboot, int item);
}

#endif //MHFU_ASS_DB_ITEM_RECORD_H
