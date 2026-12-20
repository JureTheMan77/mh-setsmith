//
// The limits a search ran with, as one line under No sets found, only those the player set.
//

#ifndef MHFU_APP_LIMITS_LINE_H
#define MHFU_APP_LIMITS_LINE_H

#include <string>
#include <vector>

#include "user_data/search_conditions.h"

namespace notices {
    // empty when no limit differs from the default; pieces the program leaves out by default do not count
    [[nodiscard]] std::string limits_line(const user_data::search_conditions& conditions, const std::vector<std::string>& default_excluded_pieces);
}

#endif //MHFU_APP_LIMITS_LINE_H
