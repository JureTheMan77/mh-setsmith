//
// What breaks on a monster and what it takes.
//

#ifndef MHFU_ASS_DB_BREAK_READER_H
#define MHFU_ASS_DB_BREAK_READER_H

#include <vector>

#include "creature.h"
#include "loaded_module.h"
#include "monster_files.h"

namespace game {
    // In the order of the game, what falls off without a reward is the last. The spheres are the ones of the kind.
    [[nodiscard]] std::vector<creature_break> read_breaks(const loaded_module& eboot, const loaded_module& task, const std::vector<sphere_record>& spheres, int kind);
}

#endif //MHFU_ASS_DB_BREAK_READER_H
