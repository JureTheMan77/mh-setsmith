//
// From what the searcher works with to names and back, against whatever game data is current.
//

#ifndef MHFU_APP_CONVERSION_H
#define MHFU_APP_CONVERSION_H

#include <map>
#include <optional>
#include <vector>

#include "data_structures/armor_set.h"
#include "data_structures/decoration.h"
#include "data_structures/game_data.h"
#include "data_structures/recipe_book.h"
#include "data_structures/weapon_tree.h"
#include "missing_name.h"
#include "resolved_search.h"
#include "saved_search.h"
#include "saved_set.h"
#include "search_conditions.h"

namespace user_data {
    [[nodiscard]] saved_set saved_set_of(const data_structures::armor_set& set, const data_structures::game_data& data);

    // the names of the set the game data does not have, in the order of the set, each once
    [[nodiscard]] std::vector<missing_name> missing_of(const saved_set& saved, const data_structures::game_data& data);

    // nothing when a piece or a decoration is missing; torso_inc is the id of the Torso Inc skill
    [[nodiscard]] std::optional<data_structures::armor_set> set_of(const saved_set& saved, const data_structures::game_data& data,
                                                                   const std::map<int, data_structures::decoration>& lookup, int torso_inc);

    // the id of the Torso Inc skill, -1 when the data has none
    [[nodiscard]] int torso_inc_of(const data_structures::game_data& data);

    // never throws for a missing name, it is listed instead
    [[nodiscard]] resolved_search resolve(const saved_search& search, const data_structures::game_data& data, const data_structures::recipe_book& recipes,
                                          const data_structures::weapon_tree& weapons);
}

#endif //MHFU_APP_CONVERSION_H
