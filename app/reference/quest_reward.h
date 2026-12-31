//
// A list a quest pays from at its end.
//

#ifndef MHFU_APP_QUEST_REWARD_H
#define MHFU_APP_QUEST_REWARD_H

#include <utility>
#include <vector>

#include "chance_row.h"
#include "reward_kind.h"

namespace user_data {
    class quest_reward {
    private:
        //// these fields cannot be changed
        reward_kind kind;
        int condition;
        std::vector<chance_row> rows;
        ////

    public:
        quest_reward(const reward_kind kind, const int condition, std::vector<chance_row> rows)
            : kind(kind), condition(condition), rows(std::move(rows)) {
        }

        [[nodiscard]] reward_kind get_kind() const {
            return kind;
        }

        // how many are hunted, minutes or points, 0 for the other kinds
        [[nodiscard]] int get_condition() const {
            return condition;
        }

        // in the order of the game
        [[nodiscard]] const std::vector<chance_row>& get_rows() const {
            return rows;
        }

        // the first draw of the main reward always takes the first row
        [[nodiscard]] bool is_sure(const chance_row& row) const {
            return kind == reward_kind::main && !rows.empty() && row == rows.front();
        }

        [[nodiscard]] bool operator==(const quest_reward&) const = default;
    };
} // user_data

#endif //MHFU_APP_QUEST_REWARD_H
