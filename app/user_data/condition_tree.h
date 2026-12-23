//
// What the window asks of its condition tree: the part the search gets, the groups that cannot hold, the name and the branches
//

#ifndef MHFU_APP_CONDITION_TREE_H
#define MHFU_APP_CONDITION_TREE_H
#include <cstddef>
#include <string>
#include <vector>

#include "condition_group.h"
#include "data_structures/game_data.h"
#include "data_structures/skill_threshold.h"
#include "search_logic/threshold_group.h"

namespace user_data {
    // indices into get_groups() from the top down, empty is the top
    using group_path = std::vector<std::size_t>;

    // the tree without its disabled thresholds and groups, the search knows no other
    [[nodiscard]] search_logic::threshold_group enabled_part(const condition_group& tree);

    // every threshold, disabled ones too, own ones first, then the groups depth first
    [[nodiscard]] std::vector<std::string> leaf_names(const condition_group& tree);

    // the thresholds of enabled_part in the same order
    [[nodiscard]] std::vector<std::string> wanted_names(const condition_group& tree);

    // enabled groups below the top without an enabled child or asking for more than they have, depth first
    [[nodiscard]] std::vector<group_path> invalid_groups(const condition_group& tree);

    // the name a new saved search is offered: the enabled thresholds of the top, a group by its name or as 1 of (A, B)
    [[nodiscard]] std::string condition_text(const condition_group& tree);

    // in every group only the highest enabled threshold of each skill, the disabled ones stay
    [[nodiscard]] condition_group highest_in_each_group(const condition_group& tree, const std::vector<data_structures::skill_threshold>& levels);

    // the threshold names of every branch of enabled_part, in the order of condition_branches
    [[nodiscard]] std::vector<std::vector<std::string>> branch_thresholds(const condition_group& tree, const data_structures::game_data& data);

    // per branch its thresholds outside the top in the order of the tree, each after the name of its group, empty when all are on the top
    [[nodiscard]] std::vector<std::string> branch_names(const condition_group& tree, const data_structures::game_data& data);
} // user_data

#endif //MHFU_APP_CONDITION_TREE_H
