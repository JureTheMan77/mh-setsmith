//
// Reads what the damage needs from the game data.
//

#ifndef MHFU_APP_FIGHT_ROWS_H
#define MHFU_APP_FIGHT_ROWS_H

#include <vector>

#include "common/sqlite_database.h"
#include "move_book.h"
#include "target.h"

namespace user_data {
    [[nodiscard]] move_book read_move_book(const common::sqlite_database& database);

    // the monsters by name, the caller begins a transaction, because the fights may be written meanwhile
    [[nodiscard]] std::vector<target> read_monsters(const common::sqlite_database& database);
} // user_data

#endif //MHFU_APP_FIGHT_ROWS_H
