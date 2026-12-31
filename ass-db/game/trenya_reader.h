//
// What the Felyne Trenya brings from his travels.
//

#ifndef MHFU_ASS_DB_TRENYA_READER_H
#define MHFU_ASS_DB_TRENYA_READER_H

#include <vector>

#include "loaded_module.h"

namespace game {
    constexpr int trenya_places = 7;

    struct trenya_item {
        int place; // from 0
        int cost; // in Pokke Points
        int item_index;
        int amount;
        double chance; // in percent, of one of the things he brings
    };

    [[nodiscard]] std::vector<trenya_item> read_trenya(const loaded_module& lobby, const loaded_module& sub, int item_count);
}

#endif //MHFU_ASS_DB_TRENYA_READER_H
