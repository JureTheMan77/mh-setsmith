//
// The spheres a monster is hit in.
//

#ifndef MHFU_ASS_DB_BODY_READER_H
#define MHFU_ASS_DB_BODY_READER_H

#include <vector>

#include "loaded_module.h"
#include "monster.h"
#include "monster_files.h"

namespace game {
    // The spheres of one kind in the order the game tries them, only the ones a shot can hit. They stand where the bones have them before any animation.
    [[nodiscard]] std::vector<body_sphere> read_body(const loaded_module& task, const monster_files& files, int kind);
}

#endif //MHFU_ASS_DB_BODY_READER_H
