//
// The search of the window, with the exclusions and arguments of setsmith-search
//

#ifndef MHFU_APP_RUN_SEARCH_H
#define MHFU_APP_RUN_SEARCH_H

#include "loaded_game.h"
#include "search_logic/search_listener.h"
#include "search_logic/search_request.h"
#include "search_logic/search_result.h"
#include "user_data/search_conditions.h"

namespace user_data {
    // the hunter and limits of the conditions with the given condition
    [[nodiscard]] search_logic::search_request request_of(const search_conditions& conditions, search_logic::threshold_group condition);

    // one worker per core, the names of the conditions are expected to be in the game data
    [[nodiscard]] search_logic::search_result run_search(const search_conditions& conditions, const loaded_game& game, search_logic::search_listener& listener);
} // user_data

#endif //MHFU_APP_RUN_SEARCH_H
