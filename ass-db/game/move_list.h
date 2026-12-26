//
// The places of every move and every single number, found by reading the code of the game.
//

#ifndef MHFU_ASS_DB_MOVE_LIST_H
#define MHFU_ASS_DB_MOVE_LIST_H

#include <vector>

#include "code_value.h"
#include "move_source.h"

namespace game {
    [[nodiscard]] std::vector<move_source> move_sources();
    [[nodiscard]] std::vector<code_value_source> code_value_sources();
}

#endif //MHFU_ASS_DB_MOVE_LIST_H
