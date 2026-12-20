//
// a condition tree taken apart into branches: the smallest sets of thresholds that meet it, a set meets the tree when it meets any branch
//

#include "condition_branches.h"

#include <algorithm>
#include <format>
#include <functional>
#include <stdexcept>

#include "search_rules.h"

namespace search_logic {
    namespace {
        using branch = std::vector<data_structures::skill_threshold>;

        // every threshold of required holds whenever every threshold of holder does
        bool covers(const branch& holder, const branch& required) {
            return std::ranges::all_of(required, [&](const data_structures::skill_threshold& wanted) {
                return std::ranges::any_of(holder, [&](const data_structures::skill_threshold& held) {
                    return held.get_skill_id() == wanted.get_skill_id() &&
                           (wanted.get_value() > 0 ? held.get_value() >= wanted.get_value() : held.get_value() <= wanted.get_value());
                });
            });
        }

        // the strictest threshold per skill in each branch, without branches that ask for all another one asks for, of equal ones the first
        std::vector<branch> smallest(const std::vector<branch>& raw) {
            std::vector<branch> strict;
            strict.reserve(raw.size());
            for (const branch& one : raw) {
                strict.push_back(strictest_threshold_per_skill(one));
            }
            std::vector<branch> kept;
            for (std::size_t index = 0; index < strict.size(); index++) {
                bool redundant = false;
                for (std::size_t other = 0; other < strict.size() && !redundant; other++) {
                    redundant = other != index && covers(strict.at(index), strict.at(other)) && (other < index || !covers(strict.at(other), strict.at(index)));
                }
                if (!redundant) {
                    kept.push_back(strict.at(index));
                }
            }
            return kept;
        }

        std::vector<branch> branches_of(const threshold_group& group, const data_structures::game_data& data, const bool is_root) {
            std::vector<std::vector<branch>> children;
            for (const std::string& name : group.get_thresholds()) {
                const std::vector<data_structures::skill_threshold> found = data.thresholds_of_names({name});
                if (found.empty()) {
                    continue;
                }
                if (!is_root && found.front().get_value() < 0) {
                    throw std::invalid_argument("A negative threshold is allowed only at the top of the condition: " + found.front().get_name());
                }
                if (group.get_at_least().has_value() && found.front().get_value() < 0) {
                    throw std::invalid_argument("A negative threshold is allowed only when the top of the condition asks for all: " + found.front().get_name());
                }
                children.push_back({{found.front()}});
            }
            for (const threshold_group& sub : group.get_groups()) {
                children.push_back(branches_of(sub, data, false));
            }
            if (children.empty() && is_root && !group.get_at_least().has_value()) {
                return {{}};
            }
            if (children.empty()) {
                throw std::invalid_argument("A group of the condition has no thresholds");
            }
            const std::size_t needed = group.get_at_least().value_or(children.size());
            if (needed == 0 || needed > children.size()) {
                throw std::invalid_argument(std::format("A group of the condition asks for {} of {}", needed, children.size()));
            }
            std::vector<branch> raw;
            std::vector<std::size_t> chosen;
            // every choice of the needed children in order, each crossed with the branches of the chosen ones
            const std::function<void(std::size_t)> choose = [&](const std::size_t from) {
                if (chosen.size() == needed) {
                    std::vector<branch> product = {{}};
                    for (const std::size_t child : chosen) {
                        std::vector<branch> next;
                        for (const branch& partial : product) {
                            for (const branch& part : children.at(child)) {
                                branch joined = partial;
                                joined.insert(joined.end(), part.begin(), part.end());
                                next.push_back(std::move(joined));
                            }
                        }
                        product = std::move(next);
                    }
                    raw.insert(raw.end(), product.begin(), product.end());
                    return;
                }
                for (std::size_t child = from; child + (needed - chosen.size()) <= children.size(); child++) {
                    chosen.push_back(child);
                    choose(child + 1);
                    chosen.pop_back();
                }
            };
            choose(0);
            return smallest(raw);
        }
    }

    condition_branches condition_branches::of(const threshold_group& root, const data_structures::game_data& data) {
        reject_both_signs(data, root.all_names());
        std::vector<data_structures::skill_threshold> thresholds;
        std::vector<std::vector<std::size_t>> branches;
        for (const branch& one : branches_of(root, data, true)) {
            std::vector<std::size_t> indices;
            for (const data_structures::skill_threshold& threshold : one) {
                const auto known = std::ranges::find_if(thresholds, [&](const data_structures::skill_threshold& other) {
                    return other.get_threshold_id() == threshold.get_threshold_id();
                });
                indices.push_back(static_cast<std::size_t>(known - thresholds.begin()));
                if (known == thresholds.end()) {
                    thresholds.push_back(threshold);
                }
            }
            std::ranges::sort(indices);
            branches.push_back(std::move(indices));
        }
        return {std::move(thresholds), std::move(branches)};
    }

    condition_branches condition_branches::branch_condition(const std::size_t index) const {
        std::vector<data_structures::skill_threshold> own;
        std::vector<std::size_t> indices;
        for (const std::size_t threshold : branches.at(index)) {
            indices.push_back(own.size());
            own.push_back(thresholds.at(threshold));
        }
        return {std::move(own), {std::move(indices)}};
    }

    bool condition_branches::is_met(const std::vector<int>& points) const {
        return std::ranges::any_of(branches, [&](const std::vector<std::size_t>& one) {
            return std::ranges::all_of(one, [&](const std::size_t index) {
                return is_threshold_reached(points[index], thresholds[index].get_value());
            });
        });
    }

    bool condition_branches::is_accepted(const data_structures::armor_set& finalized, const int max_negative_thresholds) const {
        const std::vector<data_structures::skill_threshold>& active = finalized.get_reached_thresholds();
        // a negative threshold the condition asks for is not a penalty
        const auto penalties = std::ranges::count_if(active, [&](const data_structures::skill_threshold& threshold) {
            return threshold.get_value() < 0 && std::ranges::none_of(thresholds, [&](const data_structures::skill_threshold& wanted) {
                return wanted.get_value() < 0 && wanted.get_skill_id() == threshold.get_skill_id();
            });
        });
        if (penalties > max_negative_thresholds) {
            return false;
        }
        // the points of finalize, decorations included
        const std::map<int, int>& points = finalized.get_sum_skill_points();
        return std::ranges::any_of(branches, [&](const std::vector<std::size_t>& one) {
            return std::ranges::all_of(one, [&](const std::size_t index) {
                const data_structures::skill_threshold& wanted = thresholds[index];
                // the active threshold of the skill may be stricter than the wanted one, the points decide
                const bool skill_active = std::ranges::any_of(active, [&](const data_structures::skill_threshold& threshold) {
                    return threshold.get_skill_id() == wanted.get_skill_id();
                });
                const auto skill_points = points.find(wanted.get_skill_id());
                return skill_active && skill_points != points.end() && is_threshold_reached(skill_points->second, wanted.get_value());
            });
        });
    }
} // search_logic
