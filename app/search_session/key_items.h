//
// Which materials of a cost row unlock its recipe in the smithy.
//

#ifndef MHFU_APP_KEY_ITEMS_H
#define MHFU_APP_KEY_ITEMS_H

#include <set>

#include "cost_row.h"
#include "data_structures/weapon_tree.h"
#include "smithy_book.h"

namespace user_data {
    // the item ids of the key materials of the chosen way; a weapon is forged where its path starts
    [[nodiscard]] std::set<int> key_items_of(const cost_row& row, const smithy_book& smithy, const data_structures::weapon_tree& weapons);
} // user_data

#endif //MHFU_APP_KEY_ITEMS_H
