#include "condition_edit.h"

#include <algorithm>
#include <functional>
#include <stdexcept>
#include <utility>

namespace user_data {
    namespace {
        // the tree with the group at path[depth..] replaced by what change makes of it
        condition_group edited(const condition_group& group, const group_path& path, const std::size_t depth,
                               const std::function_ref<condition_group(const condition_group&)> change) {
            if (depth == path.size()) {
                return change(group);
            }
            std::vector<condition_group> groups = group.get_groups();
            condition_group& sub = groups.at(path.at(depth));
            sub = edited(sub, path, depth + 1, change);
            return {group.get_name(), group.get_at_least(), group.is_enabled(), group.get_leaves(), std::move(groups)};
        }

        condition_group edited(const condition_group& tree, const group_path& path, const std::function_ref<condition_group(const condition_group&)> change) {
            return edited(tree, path, 0, change);
        }

        void refuse_top(const group_path& path, const char* what) {
            if (path.empty()) {
                throw std::invalid_argument(std::string("The top of the condition cannot be ") + what);
            }
        }
    }

    const condition_group& group_at(const condition_group& tree, const group_path& path) {
        const condition_group* group = &tree;
        for (const std::size_t index : path) {
            group = &group->get_groups().at(index);
        }
        return *group;
    }

    condition_group with_leaf(const condition_group& tree, const group_path& path, const std::string& name, const bool present) {
        return edited(tree, path, [&](const condition_group& group) {
            std::vector<condition_leaf> leaves = group.get_leaves();
            const auto named = [&](const condition_leaf& leaf) { return leaf.get_name() == name; };
            if (!present) {
                std::erase_if(leaves, named);
            }
            else if (std::ranges::none_of(leaves, named)) {
                leaves.emplace_back(name);
            }
            return condition_group(group.get_name(), group.get_at_least(), group.is_enabled(), std::move(leaves), group.get_groups());
        });
    }

    condition_group with_leaf_enabled(const condition_group& tree, const group_path& path, const std::size_t leaf, const bool enabled) {
        return edited(tree, path, [&](const condition_group& group) {
            std::vector<condition_leaf> leaves = group.get_leaves();
            condition_leaf& one = leaves.at(leaf);
            one = condition_leaf(one.get_name(), enabled);
            return condition_group(group.get_name(), group.get_at_least(), group.is_enabled(), std::move(leaves), group.get_groups());
        });
    }

    condition_group with_group_added(const condition_group& tree, const group_path& path) {
        return edited(tree, path, [](const condition_group& group) {
            std::vector<condition_group> groups = group.get_groups();
            groups.emplace_back("", std::nullopt, true, std::vector<condition_leaf>(), std::vector<condition_group>());
            return condition_group(group.get_name(), group.get_at_least(), group.is_enabled(), group.get_leaves(), std::move(groups));
        });
    }

    condition_group without_group(const condition_group& tree, const group_path& path) {
        refuse_top(path, "removed");
        const group_path parent(path.begin(), path.end() - 1);
        (void) group_at(tree, path);
        return edited(tree, parent, [&](const condition_group& group) {
            std::vector<condition_group> groups = group.get_groups();
            groups.erase(groups.begin() + static_cast<std::ptrdiff_t>(path.back()));
            return condition_group(group.get_name(), group.get_at_least(), group.is_enabled(), group.get_leaves(), std::move(groups));
        });
    }

    condition_group with_group_enabled(const condition_group& tree, const group_path& path, const bool enabled) {
        refuse_top(path, "turned off");
        return edited(tree, path, [&](const condition_group& group) {
            return condition_group(group.get_name(), group.get_at_least(), enabled, group.get_leaves(), group.get_groups());
        });
    }

    condition_group with_at_least(const condition_group& tree, const group_path& path, const std::optional<std::size_t> at_least) {
        refuse_top(path, "given a count");
        return edited(tree, path, [&](const condition_group& group) {
            return condition_group(group.get_name(), at_least, group.is_enabled(), group.get_leaves(), group.get_groups());
        });
    }

    condition_group with_name(const condition_group& tree, const group_path& path, std::string name) {
        refuse_top(path, "named");
        return edited(tree, path, [&](const condition_group& group) {
            return condition_group(std::move(name), group.get_at_least(), group.is_enabled(), group.get_leaves(), group.get_groups());
        });
    }

    condition_group without_leaves_named(const condition_group& tree, const std::vector<std::string>& names) {
        std::vector<condition_leaf> leaves = tree.get_leaves();
        std::erase_if(leaves, [&](const condition_leaf& leaf) { return std::ranges::contains(names, leaf.get_name()); });
        std::vector<condition_group> groups;
        for (const condition_group& sub : tree.get_groups()) {
            groups.push_back(without_leaves_named(sub, names));
        }
        return {tree.get_name(), tree.get_at_least(), tree.is_enabled(), std::move(leaves), std::move(groups)};
    }
} // user_data
