//
// The extra thresholds of the window: the first round the way setsmith-search --extra-skills finds them, then combinations on request
//

#ifndef MHFU_APP_FIND_EXTRA_H
#define MHFU_APP_FIND_EXTRA_H

#include <cstddef>
#include <string>
#include <vector>

#include "extra_progress.h"
#include "extra_result.h"
#include "extra_sets.h"
#include "loaded_game.h"
#include "stoppable_listener.h"
#include "user_data/search_conditions.h"

namespace user_data {
    // every positive threshold not chosen is searched with the conditions and at most one set; nothing when the chosen ones have no set
    [[nodiscard]] extra_result find_extra_thresholds(const search_conditions& conditions, const loaded_game& game, extra_progress& progress);

    // the thresholds of the first round: what may be added on top of the condition
    [[nodiscard]] std::vector<std::string> extra_candidates(const search_conditions& conditions, const loaded_game& game);

    // every combination is searched with the chosen thresholds, the higher one of a skill in place of the lower, and at most one set
    [[nodiscard]] extra_result find_combinations(const search_conditions& conditions, const loaded_game& game, const std::vector<std::vector<std::string>>& candidates,
                                                 extra_progress& progress);

    // the sets behind the row of a combination; branch is an index into branch_thresholds, 0 for a condition of one branch
    [[nodiscard]] extra_sets find_extra_sets(const search_conditions& conditions, const loaded_game& game, const std::vector<std::string>& combination, std::size_t branch,
                                             stoppable_listener& listener);
} // user_data

#endif //MHFU_APP_FIND_EXTRA_H
