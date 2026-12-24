//
// The best sets behind one row of extra thresholds, for one branch of the condition
//

#ifndef MHFU_APP_EXTRA_SETS_H
#define MHFU_APP_EXTRA_SETS_H

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "data_structures/armor_set.h"

namespace user_data {
    class extra_sets {
    private:
        // the thresholds of the branch and the extra ones, the highest of each skill
        std::vector<std::string> wanted;
        std::optional<data_structures::armor_set> best;
        bool penalties;
        std::optional<data_structures::armor_set> without_penalties;

    public:
        extra_sets(std::vector<std::string> wanted, std::optional<data_structures::armor_set> best, const bool penalties,
                   std::optional<data_structures::armor_set> without_penalties)
            : wanted(std::move(wanted)), best(std::move(best)), penalties(penalties), without_penalties(std::move(without_penalties)) {
        }

        [[nodiscard]] const std::vector<std::string>& get_wanted() const {
            return wanted;
        }

        // nothing when the branch has no set or the search was stopped
        [[nodiscard]] const std::optional<data_structures::armor_set>& get_best() const {
            return best;
        }

        // the best set has a negative threshold nobody asked for
        [[nodiscard]] bool has_penalties() const {
            return penalties;
        }

        // searched only when the best set has penalties, nothing when every set has them
        [[nodiscard]] const std::optional<data_structures::armor_set>& get_without_penalties() const {
            return without_penalties;
        }
    };
} // user_data

#endif //MHFU_APP_EXTRA_SETS_H
