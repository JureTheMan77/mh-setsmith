//
// upper bounds of what any completion of a partial set can reach, so that the search can drop it early
//

#include "search_bounds.h"

#include <algorithm>
#include <limits>
#include <ranges>

namespace search_logic {
    namespace {
        constexpr size_t plate_index = static_cast<size_t>(data_structures::armor_piece_type::PLATE);

        data_structures::armor_piece_type type_at(const size_t index) {
            return static_cast<data_structures::armor_piece_type>(index);
        }
    }

    search_bounds::search_bounds(const std::array<std::vector<piece_group>, 5>& groups, const condition_branches& condition_arg,
                                 const std::map<int, double>& points_per_slot_per_skill_arg, const std::map<int, double>& negative_points_per_slot_per_skill_arg,
                                 const defence_ranking& ranking_arg)
        : condition(condition_arg), desired_skill_thresholds(condition_arg.get_thresholds()), points_per_slot_per_skill(points_per_slot_per_skill_arg),
          negative_points_per_slot_per_skill(negative_points_per_slot_per_skill_arg), ranking(ranking_arg) {
        for (std::size_t branch = 0; branch < condition_arg.get_branches().size(); branch++) {
            fronts.emplace_back(groups, condition_arg.only_branch(branch), points_per_slot_per_skill_arg);
        }
        constexpr int lowest = std::numeric_limits<int>::min();
        for (size_t index = 0; index < groups.size(); index++) {
            has_candidates.at(index) = !groups.at(index).empty();
            best_piece_value.at(index) = lowest;
            best_slots.at(index) = lowest;
            best_torso_inc.at(index) = 0;
            best_threshold_points.at(index).assign(desired_skill_thresholds.size(), lowest);
            worst_threshold_points.at(index).assign(desired_skill_thresholds.size(), std::numeric_limits<int>::max());
            best_ranking_points.at(index).assign(ranking.get_skill_ids().size(), lowest);
            for (const piece_group& group : groups.at(index)) {
                const piece_profile& profile = group.get_profile();
                for (const auto& member : group.get_members()) {
                    best_piece_value.at(index) = std::max(best_piece_value.at(index), ranking.piece_value(*member));
                }
                best_slots.at(index) = std::max(best_slots.at(index), profile.get_decoration_slots());
                best_torso_inc.at(index) = std::max(best_torso_inc.at(index), profile.has_torso_inc() ? 1 : 0);
                for (auto&& [best, worst, wanted] : std::views::zip(best_threshold_points.at(index), worst_threshold_points.at(index), profile.get_wanted_points())) {
                    best = std::max(best, wanted);
                    worst = std::min(worst, wanted);
                }
                for (auto&& [best, ranked] : std::views::zip(best_ranking_points.at(index), profile.get_ranking_points())) {
                    best = std::max(best, ranked);
                }
            }
        }
    }

    int search_bounds::unchosen_sum(const partial_set& partial, const std::array<int, 5>& per_type, const bool with_plate) const {
        int sum = 0;
        for (size_t index = 0; index < per_type.size(); index++) {
            if (!partial.is_chosen(type_at(index)) && (with_plate || index != plate_index)) {
                sum += per_type.at(index);
            }
        }
        return sum;
    }

    int search_bounds::reachable_points(const partial_set& partial, const int points_without_plate, const int plate_points, const size_t index,
                                        const std::array<std::vector<int>, 5>& best_points, const int factor_low, const int factor_high) const {
        int points = points_without_plate;
        for (size_t type_index = 0; type_index < best_points.size(); type_index++) {
            if (!partial.is_chosen(type_at(type_index)) && type_index != plate_index) {
                points += best_points.at(type_index).at(index);
            }
        }
        const int plate = partial.is_chosen(data_structures::armor_piece_type::PLATE) ? plate_points : best_points.at(plate_index).at(index);
        // Torso Inc multiplies the plate, which raises positive points and lowers negative ones
        return points + std::max(plate * factor_low, plate * factor_high);
    }

    int search_bounds::lowest_points(const partial_set& partial, const size_t index, const int factor_low, const int factor_high) const {
        int points = partial.get_threshold_points().at(index);
        for (size_t type_index = 0; type_index < worst_threshold_points.size(); type_index++) {
            if (!partial.is_chosen(type_at(type_index)) && type_index != plate_index) {
                points += worst_threshold_points.at(type_index).at(index);
            }
        }
        const int plate = partial.is_chosen(data_structures::armor_piece_type::PLATE) ? partial.get_plate_threshold_points().at(index)
                                                                                      : worst_threshold_points.at(plate_index).at(index);
        // Torso Inc multiplies the plate, which lowers negative points and raises positive ones
        return points + std::min(plate * factor_low, plate * factor_high);
    }

    bool search_bounds::can_be_completed(const partial_set& partial) const {
        for (size_t index = 0; index < has_candidates.size(); index++) {
            if (!partial.is_chosen(type_at(index)) && !has_candidates.at(index)) {
                return false;
            }
        }
        return true;
    }

    int search_bounds::coarse_value(const partial_set& partial) const {
        if (!can_be_completed(partial)) {
            return std::numeric_limits<int>::min();
        }
        return partial.get_value() + unchosen_sum(partial, best_piece_value, true) + ranking.max_effect();
    }

    std::optional<int> search_bounds::best_value(const partial_set& partial) const {
        if (!can_be_completed(partial)) {
            return std::nullopt;
        }
        const int factor_low = 1 + partial.get_torso_inc_count();
        const int factor_high = factor_low + unchosen_sum(partial, best_torso_inc, true);
        const int plate_slots = partial.is_chosen(data_structures::armor_piece_type::PLATE) ? partial.get_plate_slots() : best_slots.at(plate_index);
        const int capacity = partial.get_slots_without_plate() + unchosen_sum(partial, best_slots, false) + plate_slots * factor_high;

        // negative thresholds have their own sum below, a decoration may serve one of them and a positive one at once
        const auto slots_of = [&](const size_t index) {
            const data_structures::skill_threshold& threshold = desired_skill_thresholds.at(index);
            const int points = reachable_points(partial, partial.get_threshold_points().at(index), partial.get_plate_threshold_points().at(index), index, best_threshold_points,
                                                factor_low, factor_high);
            const int missing = threshold.get_value() - points;
            if (missing <= 0) {
                return 0.0;
            }
            const auto points_per_slot = points_per_slot_per_skill.find(threshold.get_skill_id());
            if (points_per_slot == points_per_slot_per_skill.end()) {
                return std::numeric_limits<double>::infinity();
            }
            return missing / points_per_slot->second;
        };
        if (!condition.fits(slots_of, capacity)) {
            return std::nullopt;
        }
        // every decoration has at most one negative skill, as at most one positive one, so both sums hold
        double negative_slots_needed = 0;
        for (size_t index = 0; index < desired_skill_thresholds.size(); index++) {
            const data_structures::skill_threshold& threshold = desired_skill_thresholds.at(index);
            if (threshold.get_value() >= 0) {
                continue;
            }
            const int missing = lowest_points(partial, index, factor_low, factor_high) - threshold.get_value();
            if (missing <= 0) {
                continue;
            }
            const auto points_per_slot = negative_points_per_slot_per_skill.find(threshold.get_skill_id());
            if (points_per_slot == negative_points_per_slot_per_skill.end()) {
                return std::nullopt;
            }
            negative_slots_needed += missing / points_per_slot->second;
        }
        if (negative_slots_needed > capacity) {
            return std::nullopt;
        }

        std::vector<int> ranking_points;
        ranking_points.reserve(ranking.get_skill_ids().size());
        for (size_t index = 0; index < ranking.get_skill_ids().size(); index++) {
            int points = reachable_points(partial, partial.get_ranking_points().at(index), partial.get_plate_ranking_points().at(index), index, best_ranking_points, factor_low,
                                          factor_high);
            const auto points_per_slot = points_per_slot_per_skill.find(ranking.get_skill_ids().at(index));
            if (points_per_slot != points_per_slot_per_skill.end()) {
                points += static_cast<int>(capacity * points_per_slot->second);
            }
            ranking_points.push_back(points);
        }
        // a negative effect may stay inactive behind six other skills, so the bound does not go below zero
        return partial.get_value() + unchosen_sum(partial, best_piece_value, true) + std::max(0, ranking.effect_for_points(ranking_points));
    }

    bool search_bounds::completion_fits(const partial_set& partial) const {
        return std::ranges::any_of(fronts, [&](const completion_front& front) { return front.fits(partial); });
    }

    bool search_bounds::completion_fits(const partial_set& partial, const std::vector<char>& alive, std::vector<char>& still_alive) const {
        still_alive.assign(fronts.size(), 0);
        bool any = false;
        for (auto&& [was_alive, front, is_alive] : std::views::zip(alive, fronts, still_alive)) {
            if (was_alive != 0 && front.fits(partial)) {
                is_alive = 1;
                any = true;
            }
        }
        return any;
    }
} // search_logic
