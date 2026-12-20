//
// Changes of the condition tree by the path of a group, each gives a new tree.
// A path that leads nowhere throws std::out_of_range, a change the top does not allow std::invalid_argument.
//

#ifndef MHFU_APP_CONDITION_EDIT_H
#define MHFU_APP_CONDITION_EDIT_H
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "condition_group.h"
#include "condition_tree.h"

namespace user_data {
    [[nodiscard]] const condition_group& group_at(const condition_group& tree, const group_path& path);

    // present adds an enabled threshold at the end unless the group has the name, absent removes every threshold of the name
    [[nodiscard]] condition_group with_leaf(const condition_group& tree, const group_path& path, const std::string& name, bool present);

    [[nodiscard]] condition_group with_leaf_enabled(const condition_group& tree, const group_path& path, std::size_t leaf, bool enabled);

    // an empty enabled group without a name asking for all, after the other groups
    [[nodiscard]] condition_group with_group_added(const condition_group& tree, const group_path& path);

    [[nodiscard]] condition_group without_group(const condition_group& tree, const group_path& path);

    [[nodiscard]] condition_group with_group_enabled(const condition_group& tree, const group_path& path, bool enabled);

    [[nodiscard]] condition_group with_at_least(const condition_group& tree, const group_path& path, std::optional<std::size_t> at_least);

    [[nodiscard]] condition_group with_name(const condition_group& tree, const group_path& path, std::string name);

    // every threshold of these names anywhere in the tree
    [[nodiscard]] condition_group without_leaves_named(const condition_group& tree, const std::vector<std::string>& names);
} // user_data

#endif //MHFU_APP_CONDITION_EDIT_H
