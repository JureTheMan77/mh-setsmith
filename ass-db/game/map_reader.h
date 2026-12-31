//
// The maps of the quests: their rooms from the overlay game_sub, their pictures and scales from the EBOOT.
//

#ifndef MHFU_ASS_DB_MAP_READER_H
#define MHFU_ASS_DB_MAP_READER_H

#include <string>
#include <vector>

#include "icon_sheet.h"
#include "loaded_module.h"
#include "map_sheet.h"
#include "creature_route.h"
#include "quest.h"

namespace game {
    constexpr int map_count = 29;

    // names in the order of the maps, invalid_argument for another number of them
    [[nodiscard]] std::vector<map_sheet> read_maps(const loaded_module& eboot, const loaded_module& sub, const std::vector<std::string>& names);

    // as the game shows it, two floors as wide as one beside each other
    [[nodiscard]] rgba_image map_picture_of(const map_sheet& map, rgba_image drawn);

    // Where a place of a room is on the picture, as the game puts the hunter there. The secret area lies where the picture is empty.
    [[nodiscard]] picture_spot spot_of(const loaded_module& eboot, const loaded_module& sub, const map_sheet& map, int area, double x, double z);

    // the spots of the points and monsters of a quest, whose areas have to be known
    void settle_spots(const loaded_module& eboot, const loaded_module& sub, const std::vector<map_sheet>& maps, quest& one);

    // the same for the way of a monster
    void settle_spots(const loaded_module& eboot, const loaded_module& sub, const std::vector<map_sheet>& maps, creature_route& one);
}

#endif //MHFU_ASS_DB_MAP_READER_H
