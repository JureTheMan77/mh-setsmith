//
// upper bounds of what any completion of a partial set can reach, so that the search can drop it early
//

#ifndef MHFU_SET_SEARCH_SEARCH_BOUNDS_H
#define MHFU_SET_SEARCH_SEARCH_BOUNDS_H
#include <array>
#include <map>
#include <optional>
#include <vector>

#include "../data_structures/skill_threshold.h"
#include "completion_front.h"
#include "condition_branches.h"
#include "defence_ranking.h"
#include "partial_set.h"
#include "piece_group.h"

namespace search_logic {
    class search_bounds {
    private:
        condition_branches condition;
        std::vector<data_structures::skill_threshold> desired_skill_thresholds;
        std::map<int, double> points_per_slot_per_skill;
        std::map<int, double> negative_points_per_slot_per_skill;
        defence_ranking ranking;
        // per type, in the order of armor_piece_type, the largest of every property over all groups, each on its own
        std::array<bool, 5> has_candidates{};
        std::array<int, 5> best_piece_value{};
        std::array<int, 5> best_slots{};
        std::array<int, 5> best_torso_inc{};
        std::array<std::vector<int>, 5> best_threshold_points;
        // the fewest points of every threshold per type, for the negative thresholds
        std::array<std::vector<int>, 5> worst_threshold_points;
        std::array<std::vector<int>, 5> best_ranking_points;
        // one front per branch, a completion fits the condition when it fits some branch, and a branch dominates by its own thresholds only
        std::vector<completion_front> fronts;

        // the sum of a property over the types not chosen yet
        [[nodiscard]] int unchosen_sum(const partial_set& partial, const std::array<int, 5>& per_type, bool with_plate) const;

        // the points of one skill without the plate, the plate's own points and the unchosen best of the others
        [[nodiscard]] int reachable_points(const partial_set& partial, int points_without_plate, int plate_points, size_t index,
                                           const std::array<std::vector<int>, 5>& best_points, int factor_low, int factor_high) const;

        // the fewest points of one skill any completion can have, the mirror of reachable_points
        [[nodiscard]] int lowest_points(const partial_set& partial, size_t index, int factor_low, int factor_high) const;

        [[nodiscard]] bool can_be_completed(const partial_set& partial) const;

    public:
        search_bounds(const std::array<std::vector<piece_group>, 5>& groups, const condition_branches& condition_arg,
                      const std::map<int, double>& points_per_slot_per_skill_arg, const std::map<int, double>& negative_points_per_slot_per_skill_arg,
                      const defence_ranking& ranking_arg);

        // the value of the chosen pieces, the best value of the others and the largest effect of the ranking skills
        [[nodiscard]] int coarse_value(const partial_set& partial) const;

        // nothing when no completion can fit the decorations it needs, else an upper bound of the value of every completion
        [[nodiscard]] std::optional<int> best_value(const partial_set& partial) const;

        // whether some completion with the best pieces of each kind has the slots it needs, exact where best_value is not
        [[nodiscard]] bool completion_fits(const partial_set& partial) const;

        // the same for the branches alive marks, still_alive gets those that fit; a branch no completion of a partial set fits stays out for its completions
        [[nodiscard]] bool completion_fits(const partial_set& partial, const std::vector<char>& alive, std::vector<char>& still_alive) const;
    };
} // search_logic

#endif //MHFU_SET_SEARCH_SEARCH_BOUNDS_H
