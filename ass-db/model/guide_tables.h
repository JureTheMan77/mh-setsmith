//
// The tables of the reference: what the quests give and tell, the monsters and their materials.
//

#ifndef MHFU_ASS_DB_GUIDE_TABLES_H
#define MHFU_ASS_DB_GUIDE_TABLES_H

#include <vector>

#include "model.h"

namespace model {
    // in insert order. Throws runtime_error when a quest has two names or one that is not UTF-8.
    [[nodiscard]] std::vector<table> guide_tables(const game::data& from_game);
}

#endif //MHFU_ASS_DB_GUIDE_TABLES_H
