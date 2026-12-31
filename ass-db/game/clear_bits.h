//
// The bit of the save in which the game notes that a quest was cleared
//

#ifndef MHFU_ASS_DB_CLEAR_BITS_H
#define MHFU_ASS_DB_CLEAR_BITS_H

#include <map>

#include "loaded_module.h"

namespace game {
    // by the number of the quest; the game notes no event and no challenge
    [[nodiscard]] std::map<int, int> read_clear_bits(const loaded_module& eboot);
}

#endif //MHFU_ASS_DB_CLEAR_BITS_H
