//
// The ground of an area of a map: walls, water and ledges.
//

#ifndef MHFU_ASS_DB_AREA_GROUND_H
#define MHFU_ASS_DB_AREA_GROUND_H

#include <string>

#include "loaded_module.h"
#include "monster_files.h"

namespace game {
    struct area_ground {
        std::string mesh; // the walls and the ground
        loaded_module program; // knows the kinds of the ground
    };

    [[nodiscard]] area_ground read_ground(const subfile_reader& files, int area);

    // Not a giant that walks past the walls of a fortress or flies around it: a hunter that only runs straight never gets to it, so it fights on flat ground.
    [[nodiscard]] bool can_be_followed(int kind);
}

#endif //MHFU_ASS_DB_AREA_GROUND_H
