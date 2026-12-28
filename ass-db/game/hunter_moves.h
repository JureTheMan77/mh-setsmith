//
// The moves of the hunter with everything they are read from: the code, the animations and the model.
//

#ifndef MHFU_ASS_DB_HUNTER_MOVES_H
#define MHFU_ASS_DB_HUNTER_MOVES_H

#include <cstddef>
#include <vector>

#include "monster_files.h"
#include "move.h"
#include "move_reader.h"

namespace game {
    // subfiles of DATA.BIN
    constexpr std::size_t hunter_skeleton_subfile = 61;
    constexpr std::size_t first_animation_subfile = 3376; // one for every class

    struct hunter_moves {
        animation_packs animations;
        std::vector<move> moves;
    };

    // runtime_error when a file or the code is not the expected one
    [[nodiscard]] hunter_moves read_hunter_moves(const code_modules& modules, const subfile_reader& subfile);
}

#endif //MHFU_ASS_DB_HUNTER_MOVES_H
