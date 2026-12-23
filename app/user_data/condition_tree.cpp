#include "condition_tree.h"

#include <algorithm>
#include <format>
#include <optional>
#include <utility>

#include "common/string_tools.h"
#include "search_logic/condition_branches.h"
#include "user_data/threshold_choice.h"

namespace user_data {
    namespace {
        bool same_name(const std::string& left, const std::string& right) {
            return util::string_tools::fold_case(left) == util::string_tools::fold_case(right);
        }

        void collect_leaves(const condition_group& group, std::vector<std::string>& names) {
            for (const condition_leaf& leaf : group.get_leaves()) {
                names.push_back(leaf.get_name());
            }
            for (const condition_group& sub : group.get_groups()) {
                collect_leaves(sub, names);
            }
        }

        std::size_t enabled_children(const condition_group& group) {
            return static_cast<std::size_t>(std::ranges::count_if(group.get_leaves(), &condition_leaf::is_enabled) +
                                            std::ranges::count_if(group.get_groups(), &condition_group::is_enabled));
        }

        void collect_invalid(const condition_group& group, group_path& path, std::vector<group_path>& invalid) {
            if (!path.empty()) {
                const std::size_t children = enabled_children(group);
                if (children == 0 || group.get_at_least().value_or(children) == 0 || group.get_at_least().value_or(children) > children) {
                    invalid.push_back(path);
                }
            }
            for (std::size_t index = 0; index < group.get_groups().size(); index++) {
                if (group.get_groups().at(index).is_enabled()) {
                    path.push_back(index);
                    collect_invalid(group.get_groups().at(index), path, invalid);
                    path.pop_back();
                }
            }
        }

        // the enabled children joined by ", ", a group by its name or its text in parentheses
        std::string children_text(const condition_group& group) {
            std::string text;
            const auto add = [&text](const std::string& part) { text += (text.empty() ? "" : ", ") + part; };
            for (const condition_leaf& leaf : group.get_leaves()) {
                if (leaf.is_enabled()) {
                    add(leaf.get_name());
                }
            }
            for (const condition_group& sub : group.get_groups()) {
                if (!sub.is_enabled()) {
                    continue;
                }
                if (!sub.get_name().empty()) {
                    add(sub.get_name());
                    continue;
                }
                const std::string inner = "(" + children_text(sub) + ")";
                add(sub.get_at_least().has_value() ? std::format("{} of {}", sub.get_at_least().value(), inner) : inner);
            }
            return text;
        }

        struct grouped_threshold {
            std::string name;
            std::string group;
        };

        // the enabled thresholds below the top in the order of the tree, each once, with the name of the first group that holds it
        void collect_grouped(const condition_group& group, std::vector<grouped_threshold>& out) {
            for (const condition_group& sub : group.get_groups()) {
                if (!sub.is_enabled()) {
                    continue;
                }
                for (const condition_leaf& leaf : sub.get_leaves()) {
                    if (leaf.is_enabled() && std::ranges::none_of(out, [&](const grouped_threshold& known) { return same_name(known.name, leaf.get_name()); })) {
                        out.push_back({leaf.get_name(), sub.get_name()});
                    }
                }
                collect_grouped(sub, out);
            }
        }
    }

    search_logic::threshold_group enabled_part(const condition_group& tree) {
        std::vector<std::string> thresholds;
        for (const condition_leaf& leaf : tree.get_leaves()) {
            if (leaf.is_enabled()) {
                thresholds.push_back(leaf.get_name());
            }
        }
        std::vector<search_logic::threshold_group> groups;
        for (const condition_group& sub : tree.get_groups()) {
            if (sub.is_enabled()) {
                groups.push_back(enabled_part(sub));
            }
        }
        return {std::move(thresholds), std::move(groups), tree.get_at_least()};
    }

    std::vector<std::string> leaf_names(const condition_group& tree) {
        std::vector<std::string> names;
        collect_leaves(tree, names);
        return names;
    }

    std::vector<std::string> wanted_names(const condition_group& tree) {
        return enabled_part(tree).all_names();
    }

    std::vector<group_path> invalid_groups(const condition_group& tree) {
        std::vector<group_path> invalid;
        group_path path;
        collect_invalid(tree, path, invalid);
        return invalid;
    }

    std::string condition_text(const condition_group& tree) {
        return children_text(tree);
    }

    condition_group highest_in_each_group(const condition_group& tree, const std::vector<data_structures::skill_threshold>& levels) {
        std::vector<std::string> enabled;
        for (const condition_leaf& leaf : tree.get_leaves()) {
            if (leaf.is_enabled()) {
                enabled.push_back(leaf.get_name());
            }
        }
        // highest_per_skill keeps an ordered part of the names, matched here in order
        const std::vector<std::string> kept = highest_per_skill(enabled, levels);
        std::size_t next = 0;
        std::vector<condition_leaf> leaves;
        for (const condition_leaf& leaf : tree.get_leaves()) {
            if (!leaf.is_enabled()) {
                leaves.push_back(leaf);
            }
            else if (next < kept.size() && kept.at(next) == leaf.get_name()) {
                leaves.push_back(leaf);
                next++;
            }
        }
        std::vector<condition_group> groups;
        for (const condition_group& sub : tree.get_groups()) {
            groups.push_back(highest_in_each_group(sub, levels));
        }
        return {tree.get_name(), tree.get_at_least(), tree.is_enabled(), std::move(leaves), std::move(groups)};
    }

    std::vector<std::vector<std::string>> branch_thresholds(const condition_group& tree, const data_structures::game_data& data) {
        const search_logic::condition_branches branches = search_logic::condition_branches::of(enabled_part(tree), data);
        std::vector<std::vector<std::string>> out;
        for (const std::vector<std::size_t>& branch : branches.get_branches()) {
            std::vector<std::string> names;
            for (const std::size_t index : branch) {
                names.push_back(branches.get_thresholds().at(index).get_name());
            }
            out.push_back(std::move(names));
        }
        return out;
    }

    std::vector<std::string> branch_names(const condition_group& tree, const data_structures::game_data& data) {
        std::vector<grouped_threshold> grouped;
        collect_grouped(tree, grouped);
        std::erase_if(grouped, [&](const grouped_threshold& threshold) {
            return std::ranges::any_of(tree.get_leaves(), [&](const condition_leaf& leaf) { return leaf.is_enabled() && same_name(leaf.get_name(), threshold.name); });
        });
        std::vector<std::string> out;
        for (const std::vector<std::string>& branch : branch_thresholds(tree, data)) {
            std::string text;
            for (const auto& [threshold, group] : grouped) {
                // the branch has the name as the game writes it
                const auto held = std::ranges::find_if(branch, [&](const std::string& name) { return same_name(name, threshold); });
                if (held != branch.end()) {
                    text += (text.empty() ? "" : ", ") + (group.empty() ? *held : group + ": " + *held);
                }
            }
            out.push_back(std::move(text));
        }
        return out;
    }
} // user_data
