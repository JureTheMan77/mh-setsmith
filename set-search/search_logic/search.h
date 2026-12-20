//
// Created by jure on 21. 02. 26.
//

#ifndef MHFU_SET_SEARCH_SEARCH_H
#define MHFU_SET_SEARCH_SEARCH_H

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_set>
#include <vector>

#include "branch_search.h"
#include "condition_branches.h"
#include "decoration_combo.h"
#include "defence_ranking.h"
#include "piece_pool.h"
#include "search_bounds.h"
#include "search_context.h"
#include "search_listener.h"
#include "search_request.h"
#include "search_result.h"
#include "search_rules.h"
#include "search_tables.h"
#include "solution_store.h"
#include "stop_signal.h"
#include "stat_altering_skills.h"
#include "threshold_group.h"
#include "work_unit.h"
#include "../data_structures/armor_set.h"
#include "../data_structures/decoration.h"
#include "../data_structures/game_data.h"
#include "../data_structures/skill_threshold.h"

namespace search_logic {
    class search {
    private:
        // the decorations that give points to a threshold of the branches and the hunter may make
        static std::map<int, data_structures::decoration> decoration_lookup_for(const data_structures::game_data& data,
                                                                                const std::vector<data_structures::skill_threshold>& desired_skill_thresholds);

        // what stays the same during the search of the condition, the condition is already taken apart
        static search_context context_for(const data_structures::game_data& data, condition_branches condition, const search_request& request);

        // exhaustive_sets on a condition taken apart already
        static std::vector<data_structures::armor_set> exhaustive_sets_of(const data_structures::game_data& data, const condition_branches& condition, const search_request& request);

        // sorts the solutions best first
        static search_result build_result(std::vector<data_structures::armor_set> sets, std::uint64_t search_space_size, bool complete = true);

        static search_tables build_search_tables(const std::map<int, data_structures::decoration>& decoration_lookup,
                                                 const std::vector<data_structures::skill_threshold>& desired_skill_thresholds);

        // every branch of the condition with its own tables, in the order of the branches
        static std::vector<branch_search> branch_searches(const condition_branches& condition, const std::map<int, data_structures::decoration>& decoration_lookup);

        // the finalized sets of the representative that meet some branch: without decorations, else the decorations of every branch it misses, each combination once
        static std::vector<data_structures::armor_set> decorated_sets(const data_structures::armor_set& representative, const search_context& context);

        // every armor set of one unit of work, group by group, dropping the groups the bounds rule out; false when a stop cut it short
        [[nodiscard]] static bool do_work(const work_unit& unit, const search_context& context, const search_bounds& bounds, solution_store& store, search_listener& listener,
                                          stop_signal& stop);

        // the ways to decorate the set of the first members, which hold for every member since they share the profile
        static std::vector<decoration_combo> decoration_combos(const data_structures::armor_set& representative, const search_context& context);

        // every set of the members of five groups with every combination, by defence from the highest; false when a stop cut it short
        [[nodiscard]] static bool expand_to_pieces(const std::array<const piece_group*, 5>& groups, const std::vector<decoration_combo>& combos, const search_context& context,
                                                   solution_store& store, search_listener& listener, stop_signal& stop);

        // the condition and tables are those of one branch, the context gives the decorations and the skills
        static void solutions_with_decorations(const data_structures::armor_set& armor_set, const search_tables& tables, const condition_branches& condition, const search_context& context,
                                               int free_1_slots, int free_2_slots, int free_3_slots, int free_plate_slots, std::vector<std::uint8_t>& equipped_counts,
                                               std::vector<std::uint8_t>& plate_counts, std::vector<int>& current_points, std::unordered_set<std::string>& checked_combinations,
                                               std::vector<data_structures::armor_set>& solutions);

        // does the decoration move a threshold that is not reached toward it?
        static bool is_decoration_useful(const search_tables& tables, size_t decoration_index, const std::vector<int>& current_points,
                                         const condition_branches& condition);

        static void apply_contribution(const search_tables& tables, size_t decoration_index, int multiplier, std::vector<int>& current_points);

        static std::map<int, int> to_decoration_map(const std::vector<std::uint8_t>& counts, const search_tables& tables);

        static bool sort_by_quality_desc(const data_structures::armor_set& a, const data_structures::armor_set& b);

        static bool can_fit_decorations_optimistic(const data_structures::armor_set& armor_set, const std::map<int, double>& points_per_slot_per_skill, const std::map<int, double>& negative_points_per_slot_per_skill,
                                                   const condition_branches& condition, const std::vector<int>& base_points);

    public:
        // all throw std::invalid_argument on a condition condition_branches::of rejects
        // worker_count 0 means one worker per core, the found sets and the progress go to the listener, which may stop the search
        static search_result find_solutions(const data_structures::game_data& data, const search_request& request, unsigned int worker_count, search_listener& listener);

        // every set of the candidates without any cut, best first, the measure the search is checked against
        static std::vector<data_structures::armor_set> exhaustive_sets(const data_structures::game_data& data, const search_request& request);

        static search_result exhaustive_solutions(const data_structures::game_data& data, const search_request& request);
    };
} // search_logic

#endif //MHFU_SET_SEARCH_SEARCH_H
