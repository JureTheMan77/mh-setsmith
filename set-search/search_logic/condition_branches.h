//
// a condition tree taken apart into branches: the smallest sets of thresholds that meet it, a set meets the tree when it meets any branch
//

#ifndef MHFU_SET_SEARCH_CONDITION_BRANCHES_H
#define MHFU_SET_SEARCH_CONDITION_BRANCHES_H
#include <cstddef>
#include <utility>
#include <vector>

#include "../data_structures/armor_set.h"
#include "../data_structures/game_data.h"
#include "../data_structures/skill_threshold.h"
#include "threshold_group.h"

namespace search_logic {
    class condition_branches {
    private:
        // the thresholds of every branch, each once, in the order they first appear
        std::vector<data_structures::skill_threshold> thresholds;
        // per branch the indices into thresholds, ascending, the strictest threshold per skill
        std::vector<std::vector<std::size_t>> branches;

        condition_branches(std::vector<data_structures::skill_threshold> thresholds_arg, std::vector<std::vector<std::size_t>> branches_arg)
            : thresholds(std::move(thresholds_arg)), branches(std::move(branches_arg)) {
        }

    public:
        // throws std::invalid_argument on both signs of a skill, an empty group below the root, an at_least of 0 or above the children and a negative threshold below the root or at a root with at_least
        static condition_branches of(const threshold_group& root, const data_structures::game_data& data);

        [[nodiscard]] const std::vector<data_structures::skill_threshold>& get_thresholds() const {
            return thresholds;
        }

        [[nodiscard]] const std::vector<std::vector<std::size_t>>& get_branches() const {
            return branches;
        }

        // one branch as a condition of its own, its thresholds in index order
        [[nodiscard]] condition_branches branch_condition(std::size_t index) const;

        // one branch with the thresholds and indices of the whole condition, for what is indexed by get_thresholds
        [[nodiscard]] condition_branches only_branch(std::size_t index) const {
            return {thresholds, {branches.at(index)}};
        }

        // points per index of get_thresholds, true when some branch has every threshold reached
        [[nodiscard]] bool is_met(const std::vector<int>& points) const;

        // slots_of(index) gives the slots a threshold still needs, true when the positive needs of some branch, summed in index order, stay within the capacity
        template <typename SlotsOf>
        [[nodiscard]] bool fits(SlotsOf slots_of, const double capacity) const {
            for (const std::vector<std::size_t>& branch : branches) {
                double needed = 0;
                bool over = false;
                for (const std::size_t index : branch) {
                    if (thresholds[index].get_value() <= 0) {
                        continue;
                    }
                    needed += slots_of(index);
                    if (needed > capacity) {
                        over = true;
                        break;
                    }
                }
                if (!over) {
                    return true;
                }
            }
            return false;
        }

        // the penalties stay within the limit and some branch has every threshold reached by an active skill
        [[nodiscard]] bool is_accepted(const data_structures::armor_set& finalized, int max_negative_thresholds) const;
    };
} // search_logic

#endif //MHFU_SET_SEARCH_CONDITION_BRANCHES_H
