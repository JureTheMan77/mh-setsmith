//
// Created by jure on 21. 02. 26.
//

#include "search.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdlib>
#include <exception>
#include <future>
#include <limits>
#include <mutex>
#include <ranges>
#include <set>
#include <stdexcept>
#include <thread>
#include <utility>

#include "search_result.h"
#include "stat_altering_skills.h"
#include "stop_signal.h"
#include "../data_structures/skill_names.h"

namespace search_logic {
    // the pool is indexed by the armor piece type, in the order the armor set constructor takes them
    static_assert(static_cast<size_t>(data_structures::armor_piece_type::HELMET) == 0 && static_cast<size_t>(data_structures::armor_piece_type::LEGGINGS) == work_unit::slot_count - 1,
                  "the armor piece type is the slot number");

    // deeper levels gain nothing, measured on unreachable skill combinations
    constexpr size_t FRONT_CUT_LEVELS = 3;

    // above this many branches the listener hears the count before the search, there is no limit
    constexpr size_t MANY_BRANCHES = 1000;

    search_result search::find_solutions(const data_structures::game_data& data, const search_request& request, const unsigned int worker_count, search_listener& listener) {
        condition_branches condition = condition_branches::of(request.get_condition(), data);
        if (condition.get_branches().size() > MANY_BRANCHES) {
            listener.many_branches(condition.get_branches().size());
        }
        const auto candidates = [&](const data_structures::armor_piece_type type) {
            return armor_candidates(data, type, request.get_hunter_class(), request.get_hunter_sex());
        };
        std::vector<std::shared_ptr<const data_structures::armor_piece>> helmets = candidates(data_structures::armor_piece_type::HELMET);
        std::vector<std::shared_ptr<const data_structures::armor_piece>> plates = candidates(data_structures::armor_piece_type::PLATE);
        std::vector<std::shared_ptr<const data_structures::armor_piece>> gauntlets = candidates(data_structures::armor_piece_type::GAUNTLETS);
        std::vector<std::shared_ptr<const data_structures::armor_piece>> waists = candidates(data_structures::armor_piece_type::WAIST);
        std::vector<std::shared_ptr<const data_structures::armor_piece>> leggings = candidates(data_structures::armor_piece_type::LEGGINGS);

        // without a candidate for every slot there is nothing to combine
        if (helmets.empty() || plates.empty() || gauntlets.empty() || waists.empty() || leggings.empty()) {
            listener.message("No armor pieces for at least one slot, nothing to search.");
            return search_result({}, 0);
        }

        const search_context context = context_for(data, std::move(condition), request);
        const defence_ranking& ranking = context.get_ranking();
        const std::vector<data_structures::skill_threshold>& desired_skill_thresholds = context.get_condition().get_thresholds();

        // pieces that look the same to the thresholds and the ranking share one group and one decoration search
        const auto groups_of = [&](const std::vector<std::shared_ptr<const data_structures::armor_piece>>& pieces) {
            return group_by_profile(pieces, desired_skill_thresholds, context.get_stat_altering_skills().get_torso_inc_skill_id(), ranking.get_skill_ids());
        };
        std::array<std::vector<piece_group>, 5> groups = {groups_of(helmets), groups_of(plates), groups_of(gauntlets), groups_of(waists), groups_of(leggings)};
        const search_bounds bounds(groups, context.get_condition(), context.get_points_per_slot_per_skill(), context.get_negative_points_per_slot_per_skill(), ranking);
        // when no completion of the empty set fits, the cut on the first level would drop every unit
        const partial_set empty(context.get_weapon_decoration_slots(), desired_skill_thresholds.size(), ranking.get_skill_ids().size());
        const bool any_set_fits = bounds.best_value(empty).has_value() && bounds.completion_fits(empty);

        // the unit of work is a pair from the two slots with the most groups, which are picked here and
        // not compiled in, because the groups change with the desired thresholds
        const piece_pool pool(std::move(groups.at(0)), std::move(groups.at(1)), std::move(groups.at(2)), std::move(groups.at(3)), std::move(groups.at(4)));
        const size_t unit_count = pool.work_unit_count();
        const unsigned int core_count = std::max(1u, std::thread::hardware_concurrency());
        const size_t workers_to_start = std::max<size_t>(1, std::min(worker_count == 0 ? static_cast<size_t>(core_count) : worker_count, unit_count));
        listener.message(pool.describe_work(workers_to_start));

        // one store for the whole search, so every worker cuts against what the search has already found
        solution_store store(request.get_max_solutions());
        std::atomic<size_t> next_unit(0);
        std::atomic<size_t> done_units(0);
        // set by the first worker that sees the listener ask for a stop, or whose unit a stop cut short
        std::atomic<bool> stopped(false);
        stop_signal stop(listener);
        // the first exception of a worker, it stops the others and reaches the caller once they ended
        std::mutex failure_lock;
        std::exception_ptr failure;
        std::vector<std::future<void>> workers;
        workers.reserve(workers_to_start);

        try {
            for (size_t worker = 0; worker < workers_to_start; worker++) {
                workers.emplace_back(std::async(std::launch::async, [&] {
                    try {
                        for (size_t index = next_unit++; index < unit_count; index = next_unit++) {
                            if (stop.requested()) {
                                stopped = true;
                                break;
                            }
                            if (any_set_fits && !do_work(pool.unit_at(index), context, bounds, store, listener, stop)) {
                                // a unit cut short is not done
                                stopped = true;
                                break;
                            }
                            listener.unit_done(++done_units, unit_count);
                        }
                    }
                    catch (...) {
                        const std::lock_guard guard(failure_lock);
                        if (failure == nullptr) {
                            failure = std::current_exception();
                        }
                        stop.request();
                    }
                }));
            }
        }
        catch (...) {
            // a thread that does not start stops the started ones before the error reaches the caller
            stop.request();
            for (auto& worker : workers) {
                worker.wait();
            }
            throw;
        }

        for (auto& worker : workers) {
            worker.wait();
        }
        if (failure != nullptr) {
            std::rethrow_exception(failure);
        }

        // a stop asked for after every unit ran to its end leaves nothing out
        return build_result(store.take(), pool.search_space_size(), !stopped);
    }

    std::map<int, data_structures::decoration> search::decoration_lookup_for(const data_structures::game_data& data, const std::vector<data_structures::skill_threshold>& desired_skill_thresholds) {
        std::map<int, data_structures::decoration> decoration_lookup;
        for (const data_structures::decoration& jewel : data.get_decorations()) {
            if (!is_decoration_candidate(jewel, desired_skill_thresholds)) {
                continue;
            }
            // the slot sums of the bounds count a decoration once per sign
            const auto& skills = jewel.get_skills_with_points();
            if (std::ranges::count_if(skills, [](const auto& skill) { return skill.second > 0; }) > 1 || std::ranges::count_if(skills, [](const auto& skill) { return skill.second < 0; }) > 1) {
                throw std::logic_error("Decoration " + jewel.get_name() + " has two skills of one sign, the search bounds allow one positive and one negative");
            }
            decoration_lookup.emplace(jewel.get_id(), jewel);
        }
        return decoration_lookup;
    }

    search_context search::context_for(const data_structures::game_data& data, condition_branches condition, const search_request& request) {
        // first, so a database without the skills fails before the decorations are checked
        stat_altering_skills skills(data.get_skills());
        std::map<int, data_structures::decoration> decoration_lookup = decoration_lookup_for(data, condition.get_thresholds());
        // per skill, the most points per slot
        std::map<int, double> points_per_slot_per_skill = best_points_per_slot(decoration_lookup);
        std::map<int, double> negative_points_per_slot_per_skill = best_negative_points_per_slot(decoration_lookup);
        std::vector<branch_search> branches = branch_searches(condition, decoration_lookup);
        return search_context(std::move(condition), std::move(branches), std::move(decoration_lookup), std::move(skills), std::move(points_per_slot_per_skill),
                              std::move(negative_points_per_slot_per_skill), request.get_weapon_decoration_slots(), request.get_max_negative_thresholds());
    }

    search_result search::build_result(std::vector<data_structures::armor_set> sets, const std::uint64_t search_space_size, const bool complete) {
        std::ranges::sort(sets, sort_by_quality_desc);
        return search_result(std::move(sets), search_space_size, complete);
    }

    std::vector<data_structures::armor_set> search::exhaustive_sets(const data_structures::game_data& data, const search_request& request) {
        return exhaustive_sets_of(data, condition_branches::of(request.get_condition(), data), request);
    }

    std::vector<data_structures::armor_set> search::exhaustive_sets_of(const data_structures::game_data& data, const condition_branches& condition, const search_request& request) {
        const std::uint32_t max_solutions = request.get_max_solutions();
        const search_context context = context_for(data, condition, request);
        const auto candidates = [&](const data_structures::armor_piece_type type) {
            return armor_candidates(data, type, request.get_hunter_class(), request.get_hunter_sex());
        };

        std::vector<data_structures::armor_set> all;
        // every set of the candidates, without any cut by defence
        for (const auto& helmet : candidates(data_structures::armor_piece_type::HELMET)) {
            for (const auto& plate : candidates(data_structures::armor_piece_type::PLATE)) {
                for (const auto& gauntlet : candidates(data_structures::armor_piece_type::GAUNTLETS)) {
                    for (const auto& waist : candidates(data_structures::armor_piece_type::WAIST)) {
                        for (const auto& legging : candidates(data_structures::armor_piece_type::LEGGINGS)) {
                            const data_structures::armor_set armor_set(helmet, plate, gauntlet, waist, legging, context.get_weapon_decoration_slots(),
                                                                       context.get_stat_altering_skills().get_torso_inc_skill_id());
                            for (data_structures::armor_set& solution : decorated_sets(armor_set, context)) {
                                if (condition.is_accepted(solution, context.get_max_negative_thresholds())) {
                                    all.push_back(std::move(solution));
                                }
                            }
                        }
                    }
                }
            }
        }
        std::sort(all.begin(), all.end(), sort_by_quality_desc);
        if (all.size() > max_solutions) {
            all.erase(all.begin() + max_solutions, all.end());
        }
        return all;
    }

    search_result search::exhaustive_solutions(const data_structures::game_data& data, const search_request& request) {
        const condition_branches condition = condition_branches::of(request.get_condition(), data);
        std::uint64_t search_space_size = 1;
        for (const data_structures::armor_piece_type type : {data_structures::armor_piece_type::HELMET, data_structures::armor_piece_type::PLATE, data_structures::armor_piece_type::GAUNTLETS,
                                                             data_structures::armor_piece_type::WAIST, data_structures::armor_piece_type::LEGGINGS}) {
            search_space_size *= armor_candidates(data, type, request.get_hunter_class(), request.get_hunter_sex()).size();
        }
        if (search_space_size == 0) {
            return search_result({}, 0);
        }
        return build_result(exhaustive_sets_of(data, condition, request), search_space_size);
    }

    search_tables search::build_search_tables(const std::map<int, data_structures::decoration>& decoration_lookup,
                                              const std::vector<data_structures::skill_threshold>& desired_skill_thresholds) {
        std::vector<int> decoration_ids;
        std::vector<int> slot_sizes;
        decoration_ids.reserve(decoration_lookup.size());
        slot_sizes.reserve(decoration_lookup.size());
        std::vector<std::vector<int>> contributions(desired_skill_thresholds.size(), std::vector<int>(decoration_lookup.size(), 0));

        // one pass over the lookup, so nothing has to point back into it
        size_t decoration_index = 0;
        for (const auto& [decoration_id, decoration] : decoration_lookup) {
            decoration_ids.push_back(decoration_id);
            slot_sizes.push_back(decoration.get_slot_size());
            const std::map<int, int>& skills = decoration.get_skills_with_points();
            for (size_t threshold_index = 0; threshold_index < desired_skill_thresholds.size(); threshold_index++) {
                const auto points = skills.find(desired_skill_thresholds.at(threshold_index).get_skill_id());
                contributions.at(threshold_index).at(decoration_index) = points == skills.end() ? 0 : points->second;
            }
            decoration_index++;
        }
        // the tables do not change once they are built, so they are assembled in one go at the end
        return search_tables(std::move(decoration_ids), std::move(slot_sizes), std::move(contributions));
    }

    bool search::do_work(const work_unit& unit, const search_context& context, const search_bounds& bounds, solution_store& store, search_listener& listener, stop_signal& stop) {
        const condition_branches& condition = context.get_condition();
        const defence_ranking& ranking = context.get_ranking();
        const partial_set nothing(context.get_weapon_decoration_slots(), condition.get_thresholds().size(), ranking.get_skill_ids().size());
        const auto with = [&](const partial_set& partial, const data_structures::armor_piece_type type, const piece_group& group) {
            return partial.with(type, group.get_profile(), ranking.piece_value(*group.get_members().front()));
        };
        /**
         * The groups come by best defence from the highest, so once the coarse bound falls below the cut no later
         * group of the level can reach it. The cut only rises, and the comparison is strict for the reason the
         * store gives: a set that ties on defence can still win on the ids.
         */
        const auto below_cut = [&](const partial_set& partial) {
            return bounds.coarse_value(partial) < store.get_cut();
        };
        // per level the branches whose front still fits, a branch that fits no completion of a partial set fits none of its own
        std::array<std::vector<char>, FRONT_CUT_LEVELS + 1> alive;
        alive.at(0).assign(condition.get_branches().size(), 1);
        const auto ruled_out = [&](const partial_set& partial) {
            const std::optional<int> best = bounds.best_value(partial);
            if (!best.has_value() || *best < store.get_cut()) {
                return true;
            }
            const size_t level = partial.get_filled();
            return level <= FRONT_CUT_LEVELS && !bounds.completion_fits(partial, alive.at(level - 1), alive.at(level));
        };
        for (const piece_group& helmet : unit.get_helmets()) {
            const partial_set one = with(nothing, data_structures::armor_piece_type::HELMET, helmet);
            if (below_cut(one)) {
                break;
            }
            if (ruled_out(one)) {
                continue;
            }
            for (const piece_group& plate : unit.get_plates()) {
                const partial_set two = with(one, data_structures::armor_piece_type::PLATE, plate);
                if (below_cut(two)) {
                    break;
                }
                if (ruled_out(two)) {
                    continue;
                }
                for (const piece_group& gauntlet : unit.get_gauntlets()) {
                    // a unit can hold many groups, so a stop is also seen inside one
                    if (stop.requested()) {
                        return false;
                    }
                    const partial_set three = with(two, data_structures::armor_piece_type::GAUNTLETS, gauntlet);
                    if (below_cut(three)) {
                        break;
                    }
                    if (ruled_out(three)) {
                        continue;
                    }
                    for (const piece_group& waist : unit.get_waists()) {
                        const partial_set four = with(three, data_structures::armor_piece_type::WAIST, waist);
                        if (below_cut(four)) {
                            break;
                        }
                        if (ruled_out(four)) {
                            continue;
                        }
                        for (const piece_group& legging : unit.get_leggings()) {
                            const partial_set five = with(four, data_structures::armor_piece_type::LEGGINGS, legging);
                            if (below_cut(five)) {
                                break;
                            }
                            if (ruled_out(five)) {
                                continue;
                            }
                            const data_structures::armor_set representative(helmet.get_members().front(), plate.get_members().front(), gauntlet.get_members().front(),
                                                                            waist.get_members().front(), legging.get_members().front(), context.get_weapon_decoration_slots(),
                                                                            context.get_stat_altering_skills().get_torso_inc_skill_id());
                            const std::vector<decoration_combo> combos = decoration_combos(representative, context);
                            if (!combos.empty() && !expand_to_pieces({&helmet, &plate, &gauntlet, &waist, &legging}, combos, context, store, listener, stop)) {
                                return false;
                            }
                        }
                    }
                }
            }
        }
        return true;
    }

    std::vector<decoration_combo> search::decoration_combos(const data_structures::armor_set& representative, const search_context& context) {
        const defence_ranking& ranking = context.get_ranking();
        // what the ranking skills can add, the members may push a skill past the sixth slot, so never below zero
        const auto bonus_of = [&](const data_structures::armor_set& finalized) {
            std::vector<int> points;
            for (const int skill_id : ranking.get_skill_ids()) {
                const auto found = finalized.get_sum_skill_points().find(skill_id);
                points.push_back(found == finalized.get_sum_skill_points().end() ? 0 : found->second);
            }
            return std::max(0, ranking.effect_for_points(points));
        };
        std::vector<decoration_combo> combos;
        for (const data_structures::armor_set& solution : decorated_sets(representative, context)) {
            if (solution.get_equipped_decorations().empty() && solution.get_plate_decorations().empty()) {
                // valid without decorations
                combos.emplace_back(std::map<int, int>{}, std::map<int, int>{}, 0, 0, 0, 0, false, bonus_of(solution));
            }
            else {
                combos.emplace_back(solution.get_equipped_decorations(), solution.get_plate_decorations(), solution.get_free_1_slots(), solution.get_free_2_slots(),
                                    solution.get_free_3_slots(), solution.get_free_plate_slots(), true, bonus_of(solution));
            }
        }
        return combos;
    }

    std::vector<branch_search> search::branch_searches(const condition_branches& condition, const std::map<int, data_structures::decoration>& decoration_lookup) {
        std::vector<branch_search> branches;
        for (size_t index = 0; index < condition.get_branches().size(); index++) {
            condition_branches own = condition.branch_condition(index);
            search_tables tables = build_search_tables(decoration_lookup, own.get_thresholds());
            branches.emplace_back(std::move(own), std::move(tables));
        }
        return branches;
    }

    std::vector<data_structures::armor_set> search::decorated_sets(const data_structures::armor_set& representative, const search_context& context) {
        const std::vector<branch_search>& branches = context.get_branches();
        bool met_without_decorations = false;
        std::vector<data_structures::armor_set> decorated;
        // a branch the pieces meet can still fail on the six skills or a penalty, so every branch they miss gets its own decorations
        for (const branch_search& branch : branches) {
            const condition_branches& condition = branch.get_condition();
            const std::vector<data_structures::skill_threshold>& thresholds = condition.get_thresholds();
            std::vector<int> points(thresholds.size(), 0);
            for (auto&& [point, threshold] : std::views::zip(points, thresholds)) {
                point = representative.sum_skill_points_of_skill(threshold.get_skill_id());
            }
            // does the armor even have enough space for the missing skill points?
            if (!can_fit_decorations_optimistic(representative, context.get_points_per_slot_per_skill(), context.get_negative_points_per_slot_per_skill(), condition, points)) {
                continue;
            }
            if (condition.is_met(points)) {
                met_without_decorations = true;
            }
            else if (representative.has_space_for_any_decoration()) {
                std::vector<std::uint8_t> equipped_counts(branch.get_tables().get_decoration_ids().size(), 0);
                std::vector<std::uint8_t> plate_counts(branch.get_tables().get_decoration_ids().size(), 0);
                std::unordered_set<std::string> checked_combinations;
                solutions_with_decorations(representative, branch.get_tables(), condition, context, representative.get_free_1_slots(), representative.get_free_2_slots(),
                                           representative.get_free_3_slots(), representative.get_free_plate_slots(), equipped_counts, plate_counts, points, checked_combinations, decorated);
            }
        }
        std::vector<data_structures::armor_set> sets;
        if (met_without_decorations) {
            data_structures::armor_set finalized = representative;
            finalized.finalize(*context.get_stat_altering_skills().get_all_skills_with_thresholds(), context.get_decoration_lookup());
            sets.push_back(std::move(finalized));
        }
        // two branches can reach the same decorations, the first stays
        std::set<std::pair<std::map<int, int>, std::map<int, int>>> seen;
        for (data_structures::armor_set& solution : decorated) {
            if (branches.size() == 1 || seen.emplace(solution.get_equipped_decorations(), solution.get_plate_decorations()).second) {
                sets.push_back(std::move(solution));
            }
        }
        return sets;
    }

    bool search::expand_to_pieces(const std::array<const piece_group*, 5>& groups, const std::vector<decoration_combo>& combos, const search_context& context,
                                  solution_store& store, search_listener& listener, stop_signal& stop) {
        const defence_ranking& ranking = context.get_ranking();
        const stat_altering_skills& stat_altering_skills = context.get_stat_altering_skills();
        int largest_bonus = 0;
        for (const decoration_combo& combo : combos) {
            largest_bonus = std::max(largest_bonus, combo.get_defence_bonus());
        }
        // the best value the groups after each level can still add, plus the largest bonus
        std::array<int, 6> reachable_after{};
        reachable_after.at(5) = largest_bonus;
        for (size_t level = 5; level > 0; level--) {
            reachable_after.at(level - 1) = reachable_after.at(level) + ranking.piece_value(*groups.at(level - 1)->get_members().front());
        }
        // members come by defence from the highest, so the first piece below the cut ends its level
        for (const auto& helmet : groups.at(0)->get_members()) {
            const int value_of_one = ranking.piece_value(*helmet);
            if (value_of_one + reachable_after.at(1) < store.get_cut()) {
                break;
            }
            for (const auto& plate : groups.at(1)->get_members()) {
                const int value_of_two = value_of_one + ranking.piece_value(*plate);
                if (value_of_two + reachable_after.at(2) < store.get_cut()) {
                    break;
                }
                for (const auto& gauntlet : groups.at(2)->get_members()) {
                    const int value_of_three = value_of_two + ranking.piece_value(*gauntlet);
                    if (value_of_three + reachable_after.at(3) < store.get_cut()) {
                        break;
                    }
                    for (const auto& waist : groups.at(3)->get_members()) {
                        const int value_of_four = value_of_three + ranking.piece_value(*waist);
                        if (value_of_four + reachable_after.at(4) < store.get_cut()) {
                            break;
                        }
                        for (const auto& legging : groups.at(4)->get_members()) {
                            const int value_of_five = value_of_four + ranking.piece_value(*legging);
                            if (value_of_five + reachable_after.at(5) < store.get_cut()) {
                                break;
                            }
                            for (const decoration_combo& combo : combos) {
                                // a group can hold many members and a member many ways to decorate, so a stop is seen between sets
                                if (stop.requested()) {
                                    return false;
                                }
                                if (value_of_five + combo.get_defence_bonus() < store.get_cut()) {
                                    continue;
                                }
                                data_structures::armor_set armor_set(helmet, plate, gauntlet, waist, legging, context.get_weapon_decoration_slots(), stat_altering_skills.get_torso_inc_skill_id());
                                if (combo.is_decorated()) {
                                    armor_set.set_equipped_decorations(combo.get_equipped());
                                    armor_set.set_plate_decorations(combo.get_plate());
                                    armor_set.set_free_1_slots(combo.get_free_1_slots());
                                    armor_set.set_free_2_slots(combo.get_free_2_slots());
                                    armor_set.set_free_3_slots(combo.get_free_3_slots());
                                    armor_set.set_free_plate_slots(combo.get_free_plate_slots());
                                }
                                armor_set.finalize(*stat_altering_skills.get_all_skills_with_thresholds(), context.get_decoration_lookup());
                                // the six active skills and the penalties depend on every skill of the members, so each set is checked on its own
                                if (context.get_condition().is_accepted(armor_set, context.get_max_negative_thresholds())) {
                                    store.add(armor_set);
                                    listener.found(armor_set, !combo.is_decorated() ? "no decorations" : armor_set.get_plate_decorations().empty() ? "" : "torso inc");
                                }
                            }
                        }
                    }
                }
            }
        }
        return true;
    }

    void search::solutions_with_decorations(const data_structures::armor_set& armor_set, const search_tables& tables, const condition_branches& condition, const search_context& context,
                                            const int free_1_slots, const int free_2_slots, const int free_3_slots, const int free_plate_slots, std::vector<std::uint8_t>& equipped_counts,
                                            std::vector<std::uint8_t>& plate_counts, std::vector<int>& current_points, std::unordered_set<std::string>& checked_combinations,
                                            std::vector<data_structures::armor_set>& solutions) {
        const stat_altering_skills& stat_altering_skills = context.get_stat_altering_skills();
        // loop through all available decorations
        for (size_t decoration_index = 0; decoration_index < tables.get_decoration_ids().size(); decoration_index++) {
            // does this decoration still contribute to a threshold that is missing points?
            if (!is_decoration_useful(tables, decoration_index, current_points, condition)) {
                // try other decorations
                continue;
            }
            const int slot_size = tables.get_slot_sizes().at(decoration_index);

            // check for torso inc and if plate has enough space
            if (armor_set.has_torso_inc() && free_plate_slots >= slot_size) {
                // equip it in the plate, where torso inc multiplies its points
                plate_counts.at(decoration_index) += 1;
                apply_contribution(tables, decoration_index, armor_set.get_torso_inc_factor(), current_points);
                // has this combination already been checked?
                if (checked_combinations.insert(combination_key(equipped_counts, plate_counts)).second) {
                    if (condition.is_met(current_points)) {
                        // create a copy of the armor set
                        data_structures::armor_set armor_set_with_decorations(armor_set.get_helmet(), armor_set.get_plate(), armor_set.get_gauntlets(), armor_set.get_waist(),
                                                                              armor_set.get_leggings(), armor_set.get_weapon_decoration_slots(), stat_altering_skills.get_torso_inc_skill_id());
                        // set decorations as proper ones
                        armor_set_with_decorations.set_equipped_decorations(to_decoration_map(equipped_counts, tables));
                        armor_set_with_decorations.set_plate_decorations(to_decoration_map(plate_counts, tables));
                        // add decoration counts
                        armor_set_with_decorations.set_free_1_slots(free_1_slots);
                        armor_set_with_decorations.set_free_2_slots(free_2_slots);
                        armor_set_with_decorations.set_free_3_slots(free_3_slots);
                        armor_set_with_decorations.set_free_plate_slots(free_plate_slots - slot_size);
                        armor_set_with_decorations.finalize(*stat_altering_skills.get_all_skills_with_thresholds(), context.get_decoration_lookup());
                        // every combination, the caller decides which sets it accepts
                        solutions.push_back(armor_set_with_decorations);
                    }
                    else {
                        // armor set is not (yet) valid, recurse with this plate decoration equipped
                        solutions_with_decorations(armor_set, tables, condition, context, free_1_slots, free_2_slots, free_3_slots, free_plate_slots - slot_size, equipped_counts,
                                                   plate_counts, current_points, checked_combinations, solutions);
                    }
                }
                // take it back out
                plate_counts.at(decoration_index) -= 1;
                apply_contribution(tables, decoration_index, -armor_set.get_torso_inc_factor(), current_points);
            }

            // does the armor set have enough space?
            if (!has_space_for_decoration_of_size(slot_size, free_1_slots, free_2_slots, free_3_slots)) {
                // no space for this decoration
                continue;
            }

            // armor set has space, equip it
            int next_free_1_slots = free_1_slots;
            int next_free_2_slots = free_2_slots;
            int next_free_3_slots = free_3_slots;
            consume_decoration_slot(slot_size, next_free_1_slots, next_free_2_slots, next_free_3_slots);

            // add this decoration
            equipped_counts.at(decoration_index) += 1;
            apply_contribution(tables, decoration_index, 1, current_points);

            if (checked_combinations.insert(combination_key(equipped_counts, plate_counts)).second) {
                if (condition.is_met(current_points)) {
                    // create a copy
                    data_structures::armor_set armor_set_with_decorations(armor_set.get_helmet(), armor_set.get_plate(), armor_set.get_gauntlets(), armor_set.get_waist(), armor_set.get_leggings(),
                                                                          armor_set.get_weapon_decoration_slots(), stat_altering_skills.get_torso_inc_skill_id());
                    // set decorations as proper ones
                    armor_set_with_decorations.set_equipped_decorations(to_decoration_map(equipped_counts, tables));
                    armor_set_with_decorations.set_plate_decorations(to_decoration_map(plate_counts, tables));
                    // add decoration counts
                    armor_set_with_decorations.set_free_1_slots(next_free_1_slots);
                    armor_set_with_decorations.set_free_2_slots(next_free_2_slots);
                    armor_set_with_decorations.set_free_3_slots(next_free_3_slots);
                    armor_set_with_decorations.set_free_plate_slots(free_plate_slots);
                    armor_set_with_decorations.finalize(*stat_altering_skills.get_all_skills_with_thresholds(), context.get_decoration_lookup());
                    // every combination, the caller decides which sets it accepts
                    solutions.push_back(armor_set_with_decorations);
                    // every threshold is reached, so deeper recursion adds nothing, but restore the buffers first
                    equipped_counts.at(decoration_index) -= 1;
                    apply_contribution(tables, decoration_index, -1, current_points);
                    return;
                }

                // armor set is not (yet) valid, recurse with this decoration equipped
                solutions_with_decorations(armor_set, tables, condition, context, next_free_1_slots, next_free_2_slots, next_free_3_slots, free_plate_slots, equipped_counts,
                                           plate_counts, current_points, checked_combinations, solutions);
            }

            // take it back out
            equipped_counts.at(decoration_index) -= 1;
            apply_contribution(tables, decoration_index, -1, current_points);
        }
    }

    bool search::is_decoration_useful(const search_tables& tables, const size_t decoration_index, const std::vector<int>& current_points,
                                      const condition_branches& condition) {
        const std::vector<data_structures::skill_threshold>& desired_skill_thresholds = condition.get_thresholds();
        // every threshold lies on a branch and a missed one leaves its branch unmet, so the branches need not be walked
        for (size_t threshold_index = 0; threshold_index < desired_skill_thresholds.size(); threshold_index++) {
            const int value = desired_skill_thresholds.at(threshold_index).get_value();
            if (is_threshold_reached(current_points.at(threshold_index), value)) {
                continue;
            }
            const int contribution = tables.get_contributions().at(threshold_index).at(decoration_index);
            // only points in the direction of the threshold bring it closer
            if ((contribution > 0 && value > 0) || (contribution < 0 && value < 0)) {
                return true;
            }
        }
        return false;
    }

    void search::apply_contribution(const search_tables& tables, const size_t decoration_index, const int multiplier, std::vector<int>& current_points) {
        for (auto&& [points, contributions] : std::views::zip(current_points, tables.get_contributions())) {
            points += contributions.at(decoration_index) * multiplier;
        }
    }

    std::map<int, int> search::to_decoration_map(const std::vector<std::uint8_t>& counts, const search_tables& tables) {
        std::map<int, int> result;
        for (const auto& [count, decoration_id] : std::views::zip(counts, tables.get_decoration_ids())) {
            if (count > 0) {
                result.emplace(decoration_id, count);
            }
        }
        return result;
    }

    bool search::sort_by_quality_desc(const data_structures::armor_set& a, const data_structures::armor_set& b) {
        // the same total order the solution queue uses, best first
        return b < a;
    }

    bool search::can_fit_decorations_optimistic(const data_structures::armor_set& armor_set, const std::map<int, double>& points_per_slot_per_skill, const std::map<int, double>& negative_points_per_slot_per_skill,
                                                const condition_branches& condition, const std::vector<int>& base_points) {
        const std::vector<data_structures::skill_threshold>& desired_skill_thresholds = condition.get_thresholds();
        int decoration_slots_count = armor_set.get_free_1_slots() + armor_set.get_free_2_slots() * 2 + armor_set.get_free_3_slots() * 3;
        if (armor_set.has_torso_inc()) {
            decoration_slots_count += armor_set.get_free_plate_slots() * armor_set.get_torso_inc_factor();
        }

        // negative thresholds have their own sum below, a decoration may serve one of them and a positive one at once
        const auto slots_of = [&](const size_t threshold_index) {
            const data_structures::skill_threshold& threshold = desired_skill_thresholds.at(threshold_index);
            const int missing_skill_points = threshold.get_value() - base_points.at(threshold_index);
            if (missing_skill_points <= 0) {
                // the armor pieces alone already reach this threshold, no decoration needed
                return 0.0;
            }
            // some skills do not have decorations - Status Res
            const auto points_per_slot = points_per_slot_per_skill.find(threshold.get_skill_id());
            if (points_per_slot == points_per_slot_per_skill.end()) {
                return std::numeric_limits<double>::infinity();
            }
            return missing_skill_points / points_per_slot->second;
        };
        if (!condition.fits(slots_of, decoration_slots_count)) {
            return false;
        }
        // every decoration has at most one negative skill, as at most one positive one, so both sums hold
        double negative_slots_needed = 0;
        for (size_t threshold_index = 0; threshold_index < desired_skill_thresholds.size(); threshold_index++) {
            const data_structures::skill_threshold& threshold = desired_skill_thresholds.at(threshold_index);
            if (threshold.get_value() >= 0) {
                continue;
            }
            const int missing_skill_points = base_points.at(threshold_index) - threshold.get_value();
            if (missing_skill_points <= 0) {
                continue;
            }
            const auto points_per_slot = negative_points_per_slot_per_skill.find(threshold.get_skill_id());
            if (points_per_slot == negative_points_per_slot_per_skill.end()) {
                return false;
            }
            negative_slots_needed += missing_skill_points / points_per_slot->second;
            if (negative_slots_needed > decoration_slots_count) {
                return false;
            }
        }
        return true;
    }
} // search_logic
