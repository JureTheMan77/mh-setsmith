//
// leaves out of the game data what the hunter excluded, before a search starts
//

#ifndef MHFU_SET_SEARCH_EXCLUSION_FILTER_H
#define MHFU_SET_SEARCH_EXCLUSION_FILTER_H

#include "data_structures/exclusions.h"
#include "data_structures/game_data.h"
#include "data_structures/recipe_book.h"

namespace search_logic {
    // the same data without the excluded pieces and decorations, skills untouched
    // a material leaves out a piece or decoration only when every recipe of it needs one of the excluded materials
    data_structures::game_data apply_exclusions(const data_structures::game_data& data, const data_structures::recipe_book& recipes, const data_structures::exclusions& excluded);
} // search_logic

#endif //MHFU_SET_SEARCH_EXCLUSION_FILTER_H
