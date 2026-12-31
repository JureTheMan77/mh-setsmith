//
// What the Pokke Farm gives.
//

#ifndef MHFU_ASS_DB_FARM_READER_H
#define MHFU_ASS_DB_FARM_READER_H

#include <vector>

#include "loaded_module.h"
#include "progress_reader.h"
#include "unlock.h"

namespace game {
    // the field has a list of its own for each of three seeds
    enum class farm_place { mine, bugs, net, field, field_red, field_green, field_yellow, cave };

    struct farm_item {
        farm_place place;
        int level; // from 0, the last one that is reached counts
        unlock after;
        int item_index;
        int amount;
        // in percent, by the spot of the mine, the way the bugs are caught or, in the cave, whether it is the first thing found
        double least;
        double most;
    };

    [[nodiscard]] std::vector<farm_item> read_farm(const loaded_module& sub, const progress_reader& progress, int item_count);
}

#endif //MHFU_ASS_DB_FARM_READER_H
