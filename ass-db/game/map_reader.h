//
// The maps of the quests: their rooms from the overlay game_sub, their pictures and scales from the EBOOT.
//

#ifndef MHFU_ASS_DB_MAP_READER_H
#define MHFU_ASS_DB_MAP_READER_H

#include <optional>
#include <string>
#include <vector>

#include "loaded_module.h"
#include "map_sheet.h"
#include "quest.h"

namespace game {
    constexpr int map_count = 29;

    // names in the order of the maps, invalid_argument for another number of them
    [[nodiscard]] std::vector<map_sheet> read_maps(const loaded_module& eboot, const loaded_module& sub, const std::vector<std::string>& names);

    // Where a place of a room is on the picture, as the game puts the hunter there. Nothing for an area the picture does not show.
    [[nodiscard]] std::optional<picture_spot> spot_of(const loaded_module& eboot, const loaded_module& sub, const map_sheet& map, int area, double x, double z);

    // the spots of the points and monsters of a quest, whose areas have to be known
    void settle_spots(const loaded_module& eboot, const loaded_module& sub, const std::vector<map_sheet>& maps, quest& one);
}

#endif //MHFU_ASS_DB_MAP_READER_H
