//
// Where the monsters on the routes sleep with little health left, read from their programs.
//

#ifndef MHFU_ASS_DB_NEST_READER_H
#define MHFU_ASS_DB_NEST_READER_H

#include <vector>

#include "creature_route.h"
#include "map_sheet.h"
#include "monster_files.h"
#include "move_reader.h"

namespace game {
    // fills in whether they sleep and the nests, but not the spots on the pictures
    void read_nests(const code_modules& modules, const std::vector<map_sheet>& maps, const subfile_reader& files, std::vector<creature_route>& routes);
}

#endif //MHFU_ASS_DB_NEST_READER_H
