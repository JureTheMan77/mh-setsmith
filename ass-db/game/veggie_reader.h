//
// What the Veggie Elder of a zone gives for the items of the hunter.
//

#ifndef MHFU_ASS_DB_VEGGIE_READER_H
#define MHFU_ASS_DB_VEGGIE_READER_H

#include <vector>

#include "chance_list.h"
#include "loaded_module.h"
#include "map_sheet.h"
#include "quest.h"

namespace game {
    struct veggie_trade {
        int map;
        int given; // he takes the first one of his list the hunter has
        int first;
        int second; // one time in five, always with Felyne Negotiations
    };

    [[nodiscard]] std::vector<veggie_trade> read_veggie_trades(const loaded_module& task, int item_count);

    // He stands in one of two places of an area, the game draws which. In a treasure hunt he is not there.
    struct veggie_spot {
        int map;
        int area;
        picture_spot spot;
    };

    [[nodiscard]] std::vector<veggie_spot> read_veggie_spots(const loaded_module& eboot, const loaded_module& sub, const std::vector<map_sheet>& maps);

    // what he gives to a hunter with nothing for him, the same in every zone
    [[nodiscard]] chance_list read_veggie_gifts(const loaded_module& task, int item_count);
}

#endif //MHFU_ASS_DB_VEGGIE_READER_H
