//
// What the search for combinations of extra thresholds found
//

#ifndef MHFU_APP_EXTRA_RESULT_H
#define MHFU_APP_EXTRA_RESULT_H

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "extra_combination.h"

namespace user_data {
    class extra_result {
    private:
        // in the order of the candidates
        std::vector<extra_combination> found;
        // the searched combinations without a set, in the order of the candidates
        std::vector<std::vector<std::string>> unreachable;
        bool base_has_sets;
        bool complete;
        // the names of the branches of the condition, empty for a condition of one branch
        std::vector<std::string> branch_names;
        std::optional<int> base_defence;

    public:
        extra_result(std::vector<extra_combination> found, std::vector<std::vector<std::string>> unreachable, const bool base_has_sets, const bool complete,
                     std::vector<std::string> branch_names = {}, const std::optional<int> base_defence = std::nullopt)
            : found(std::move(found)), unreachable(std::move(unreachable)), base_has_sets(base_has_sets), complete(complete), branch_names(std::move(branch_names)),
              base_defence(base_defence) {
        }

        [[nodiscard]] const std::vector<std::string>& get_branch_names() const {
            return branch_names;
        }

        [[nodiscard]] const std::vector<extra_combination>& get_found() const {
            return found;
        }

        [[nodiscard]] const std::vector<std::vector<std::string>>& get_unreachable() const {
            return unreachable;
        }

        // without a set for the chosen thresholds no candidate is searched
        [[nodiscard]] bool has_base_sets() const {
            return base_has_sets;
        }

        // the final defence of the best set without extra thresholds, only the first round searches it
        [[nodiscard]] std::optional<int> get_base_defence() const {
            return base_defence;
        }

        // false when stopped before the last candidate
        [[nodiscard]] bool is_complete() const {
            return complete;
        }
    };
} // user_data

#endif //MHFU_APP_EXTRA_RESULT_H
