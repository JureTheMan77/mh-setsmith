//
// How much of each choice gives the most within some limits.
//

#ifndef MHFU_APP_BEST_SHARES_H
#define MHFU_APP_BEST_SHARES_H

#include <vector>

namespace user_data {
    // costs has a row for each limit and in it a cost for each choice, below 0 when the choice gives some back. No limit is below 0.
    // Throws invalid_argument when a choice could go on forever.
    [[nodiscard]] std::vector<double> best_shares(const std::vector<double>& gains, const std::vector<std::vector<double>>& costs, const std::vector<double>& limits);
} // user_data

#endif //MHFU_APP_BEST_SHARES_H
