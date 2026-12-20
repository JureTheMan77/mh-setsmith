//
// The rules of choosing thresholds: one threshold per skill, the highest one
//

#ifndef MHFU_APP_THRESHOLD_CHOICE_H
#define MHFU_APP_THRESHOLD_CHOICE_H

#include <string>
#include <vector>

#include "data_structures/skill_threshold.h"

namespace user_data {
    // the chosen names in their order with only the highest threshold of each skill, a name levels lack stays
    [[nodiscard]] std::vector<std::string> highest_per_skill(const std::vector<std::string>& chosen, const std::vector<data_structures::skill_threshold>& levels);
    // the names of levels below a chosen threshold of the same skill, in the order of levels
    [[nodiscard]] std::vector<std::string> blocked_by(const std::vector<std::string>& chosen, const std::vector<data_structures::skill_threshold>& levels);
} // user_data

#endif //MHFU_APP_THRESHOLD_CHOICE_H
