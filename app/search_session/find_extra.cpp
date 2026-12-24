#include "find_extra.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "run_search.h"
#include "search_logic/condition_branches.h"
#include "search_logic/exclusion_filter.h"
#include "search_logic/search.h"
#include "user_data/threshold_choice.h"
#include "user_data/condition_tree.h"

namespace user_data {
    namespace {
        // whether a set exists and the defence of the best one are all the tab needs
        constexpr std::uint32_t ONE_SET = 1;

        search_logic::search_result best_set(const data_structures::game_data& data, const search_conditions& conditions, const search_logic::threshold_group& condition,
                                             search_logic::search_listener& listener) {
            return search_logic::search::find_solutions(data, request_of(conditions, condition).with_max_solutions(ONE_SET), 0, listener);
        }

        // a higher extra threshold replaces the lower one of the branch
        std::vector<std::string> with_combination(std::vector<std::string> branch, const std::vector<std::string>& combination, const data_structures::game_data& data) {
            branch.insert(branch.end(), combination.begin(), combination.end());
            return highest_per_skill(branch, data.thresholds_of_names(branch));
        }

        // the row of a combination from the best set of the whole condition, for a condition of one branch
        std::optional<extra_combination> through_tree(const data_structures::game_data& data, const search_conditions& conditions,
                                                      const std::vector<std::string>& combination, const search_logic::threshold_group& wanted,
                                                      extra_progress& progress) {
            const search_logic::search_result result = best_set(data, conditions, wanted, progress);
            if (result.get_sets().empty()) {
                return std::nullopt;
            }
            return extra_combination(combination, result.get_sets().front().get_final_defence());
        }

        // a tree is reached when one of its branches is, so the branches replace the search of the whole tree and the best branch gives the row
        std::optional<extra_combination> through_branches(const data_structures::game_data& data, const search_conditions& conditions,
                                                          const std::vector<std::vector<std::string>>& branches, const std::vector<std::string>& combination,
                                                          extra_progress& progress) {
            std::vector<std::optional<int>> branch_defences;
            // an empty branch is below every defence
            std::optional<int> best_defence;
            for (const std::vector<std::string>& branch : branches) {
                const std::vector<std::string> alone = with_combination(branch, combination, data);
                const search_logic::search_result result = best_set(data, conditions, search_logic::threshold_group::all_of(alone), progress);
                if (progress.should_stop()) {
                    return std::nullopt;
                }
                if (result.get_sets().empty()) {
                    branch_defences.emplace_back(std::nullopt);
                    continue;
                }
                const int defence = result.get_sets().front().get_final_defence();
                branch_defences.emplace_back(defence);
                best_defence = std::max(best_defence, std::optional(defence));
            }
            if (!best_defence.has_value()) {
                return std::nullopt;
            }
            return extra_combination(combination, best_defence.value(), std::move(branch_defences));
        }

        // data is the game data without what the conditions leave out; the extra thresholds go on the top of the tree, a higher one replaces the lower one there
        extra_result combinations_in(const data_structures::game_data& data, const search_conditions& conditions,
                                     const std::vector<std::vector<std::string>>& candidates, extra_progress& progress) {
            const search_logic::threshold_group tree = enabled_part(conditions.get_condition());
            const std::vector<std::vector<std::string>> branches = branch_thresholds(conditions.get_condition(), data);
            std::vector<std::string> names;
            if (branches.size() > 1) {
                names = branch_names(conditions.get_condition(), data);
            }
            progress.set_branch_names(names);
            progress.begin(candidates.size());
            const auto stopped = [&] { return extra_result(progress.snapshot(), progress.unreachable_snapshot(), true, false, names, progress.base_defence()); };
            // the progress keeps what is done, the result is its last snapshot
            for (const std::vector<std::string>& combination : candidates) {
                if (progress.should_stop()) {
                    return stopped();
                }
                const search_logic::threshold_group wanted(with_combination(tree.get_thresholds(), combination, data), tree.get_groups(), std::nullopt);
                std::optional<extra_combination> reachable = branches.size() > 1 ? through_branches(data, conditions, branches, combination, progress)
                                                                                 : through_tree(data, conditions, combination, wanted, progress);
                if (progress.should_stop()) {
                    // a stopped search may have missed its set
                    return stopped();
                }
                progress.candidate_done(combination, std::move(reachable));
            }
            return {progress.snapshot(), progress.unreachable_snapshot(), true, true, names, progress.base_defence()};
        }
    }

    std::vector<std::string> extra_candidates(const search_conditions& conditions, const loaded_game& game) {
        const search_logic::threshold_group tree = enabled_part(conditions.get_condition());
        std::vector<std::string> in_groups;
        for (const search_logic::threshold_group& group : tree.get_groups()) {
            in_groups.append_range(group.all_names());
        }
        return game.get_data().extra_candidates(tree.get_thresholds(), in_groups);
    }

    extra_result find_extra_thresholds(const search_conditions& conditions, const loaded_game& game, extra_progress& progress) {
        const data_structures::game_data data = search_logic::apply_exclusions(game.get_data(), game.get_recipes(), conditions.get_excluded());
        const search_logic::search_result base = best_set(data, conditions, enabled_part(conditions.get_condition()), progress);
        if (base.get_sets().empty()) {
            return {{}, {}, false, !progress.should_stop()};
        }
        if (!progress.should_stop()) {
            // a stopped search may have missed the best set
            progress.set_base_defence(base.get_sets().front().get_final_defence());
        }
        std::vector<std::vector<std::string>> candidates;
        for (std::string& candidate : extra_candidates(conditions, game)) {
            candidates.push_back({std::move(candidate)});
        }
        return combinations_in(data, conditions, candidates, progress);
    }

    extra_result find_combinations(const search_conditions& conditions, const loaded_game& game, const std::vector<std::vector<std::string>>& candidates,
                                   extra_progress& progress) {
        return combinations_in(search_logic::apply_exclusions(game.get_data(), game.get_recipes(), conditions.get_excluded()), conditions, candidates, progress);
    }

    extra_sets find_extra_sets(const search_conditions& conditions, const loaded_game& game, const std::vector<std::string>& combination, const std::size_t branch,
                               stoppable_listener& listener) {
        const data_structures::game_data data = search_logic::apply_exclusions(game.get_data(), game.get_recipes(), conditions.get_excluded());
        std::vector<std::string> wanted = with_combination(branch_thresholds(conditions.get_condition(), data).at(branch), combination, data);
        const search_logic::threshold_group condition = search_logic::threshold_group::all_of(wanted);
        const search_logic::search_result any = best_set(data, conditions, condition, listener);
        if (listener.should_stop() || any.get_sets().empty()) {
            return {std::move(wanted), std::nullopt, false, std::nullopt};
        }
        const data_structures::armor_set& best = any.get_sets().front();
        // the search itself says what counts as a penalty
        if (search_logic::condition_branches::of(condition, data).is_accepted(best, 0)) {
            return {std::move(wanted), best, false, std::nullopt};
        }
        const search_logic::search_result clean =
            search_logic::search::find_solutions(data, request_of(conditions, condition).with_max_solutions(ONE_SET).with_max_negative_thresholds(0), 0, listener);
        if (listener.should_stop()) {
            return {std::move(wanted), std::nullopt, false, std::nullopt};
        }
        return {std::move(wanted), best, true, clean.get_sets().empty() ? std::nullopt : std::optional(clean.get_sets().front())};
    }
} // user_data
