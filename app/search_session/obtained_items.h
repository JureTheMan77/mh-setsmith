//
// Every item the hunter has ever had, as far as the owned list tells.
//

#ifndef MHFU_APP_OBTAINED_ITEMS_H
#define MHFU_APP_OBTAINED_ITEMS_H

#include <optional>
#include <set>

#include "loaded_game.h"
#include "user_data/owned_list.h"

namespace user_data {
    // item ids: what the save remembers and what is in the boxes now; nothing when no save told the progress
    [[nodiscard]] std::optional<std::set<int>> obtained_items(const loaded_game& game, const owned_list& owned);
} // user_data

#endif //MHFU_APP_OBTAINED_ITEMS_H
