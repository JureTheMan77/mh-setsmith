//
// Thresholds that can be added together to the chosen ones, with the best set for all of them
//

#ifndef MHFU_APP_EXTRA_COMBINATION_H
#define MHFU_APP_EXTRA_COMBINATION_H

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "combination_book.h"

namespace user_data {
    class extra_combination {
    private:
        // in canonical order
        std::vector<std::string> skills;
        // the final defence of the best set
        int best_defence;
        // the other positive thresholds of the best set, in canonical order
        std::vector<std::string> also_on_set;
        // per branch of the condition the final defence of its best set, nothing without one; empty for a condition of one branch
        std::vector<std::optional<int>> branch_defences;

    public:
        extra_combination(std::vector<std::string> skills, const int best_defence, std::vector<std::string> also_on_set,
                          std::vector<std::optional<int>> branch_defences = {})
            : skills(canonical(std::move(skills))), best_defence(best_defence), also_on_set(canonical(std::move(also_on_set))),
              branch_defences(std::move(branch_defences)) {
        }

        [[nodiscard]] const std::vector<std::string>& get_skills() const {
            return skills;
        }

        [[nodiscard]] int get_best_defence() const {
            return best_defence;
        }

        [[nodiscard]] const std::vector<std::string>& get_also_on_set() const {
            return also_on_set;
        }

        [[nodiscard]] const std::vector<std::optional<int>>& get_branch_defences() const {
            return branch_defences;
        }
    };
} // user_data

#endif //MHFU_APP_EXTRA_COMBINATION_H
