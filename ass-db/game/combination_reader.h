//
// What can be combined, from the EBOOT.
//

#ifndef MHFU_ASS_DB_COMBINATION_READER_H
#define MHFU_ASS_DB_COMBINATION_READER_H

#include <vector>

#include "combination.h"
#include "loaded_module.h"

namespace game {
    [[nodiscard]] std::vector<combination> read_combinations(const loaded_module& eboot, int item_count);
}

#endif //MHFU_ASS_DB_COMBINATION_READER_H
