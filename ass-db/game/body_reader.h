//
// The spheres a monster is hit in.
//

#ifndef MHFU_ASS_DB_BODY_READER_H
#define MHFU_ASS_DB_BODY_READER_H

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "loaded_module.h"
#include "monster.h"
#include "skeleton_reader.h"

namespace game {
    // a file of DATA.BIN by its number
    using subfile_reader = std::function<std::string(std::size_t)>;

    // The spheres of one kind in the order the game tries them, only the ones a shot can hit. They stand where the bones have them before any animation.
    // The list lies in task or, for many of the kinds, in an overlay of their own.
    [[nodiscard]] std::vector<body_sphere> read_body(const loaded_module& task, const subfile_reader& files, int kind);
}

#endif //MHFU_ASS_DB_BODY_READER_H
