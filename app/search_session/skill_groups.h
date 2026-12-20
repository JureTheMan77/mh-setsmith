//
// The themed skill groups of the skill picker
//

#ifndef MHFU_APP_SKILL_GROUPS_H
#define MHFU_APP_SKILL_GROUPS_H

#include <vector>

#include "data_structures/skill_threshold.h"
#include "name_group.h"
#include "skill_group.h"

namespace user_data {
    // the groups in the order the picker shows them, a skill may be in several
    [[nodiscard]] const std::vector<skill_group>& skill_groups();
    // the sorted names of the thresholds per group, groups without names left out
    [[nodiscard]] std::vector<name_group> threshold_groups(const std::vector<data_structures::skill_threshold>& thresholds);
} // user_data

#endif //MHFU_APP_SKILL_GROUPS_H
