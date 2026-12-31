//
// The maps of the quests from the overlay game_sub.
//

#ifndef MHFU_ASS_DB_MAP_READER_H
#define MHFU_ASS_DB_MAP_READER_H

#include <vector>

#include "loaded_module.h"

namespace game {
    // the numbers of the rooms of a map by its areas, the camp first
    [[nodiscard]] std::vector<int> rooms_of(const loaded_module& sub, int map);
}

#endif //MHFU_ASS_DB_MAP_READER_H
