//
// Lets the large monsters of the quests go their way with the code of the game.
//

#ifndef MHFU_ASS_DB_ROUTE_READER_H
#define MHFU_ASS_DB_ROUTE_READER_H

#include <cstddef>
#include <functional>
#include <vector>

#include "creature.h"
#include "creature_route.h"
#include "map_sheet.h"
#include "monster_files.h"
#include "motion_watch.h"
#include "move_reader.h"
#include "quest.h"

namespace game {
    // Quests that ask for the same way share a route, each of their large monsters gets its number in the list. One on a map with a single area gets none.
    [[nodiscard]] std::vector<creature_route> plan_routes(const std::vector<map_sheet>& maps, const std::vector<creature>& creatures, const std::vector<quest*>& quests);

    // Fills in the routes with these numbers but not the spots on the pictures. Throws reading_stopped when it was asked to stop.
    void follow_routes(const code_modules& modules, const std::vector<map_sheet>& maps, const std::function<const monster_files&(int kind)>& files_of, const std::vector<std::size_t>& numbers, std::vector<creature_route>& routes, const motion_watch& watch);
}

#endif //MHFU_ASS_DB_ROUTE_READER_H
