//
// The money, the time and what a quest asks of the hunter.
//

#ifndef MHFU_APP_QUEST_TERMS_H
#define MHFU_APP_QUEST_TERMS_H

#include <string>
#include <utility>

namespace user_data {
    class quest_terms {
    private:
        //// these fields cannot be changed
        int fee;
        int reward;
        int penalty;
        int minutes;
        std::string requirement;
        ////

    public:
        quest_terms(const int fee, const int reward, const int penalty, const int minutes, std::string requirement)
            : fee(fee), reward(reward), penalty(penalty), minutes(minutes), requirement(std::move(requirement)) {
        }

        [[nodiscard]] int get_fee() const {
            return fee;
        }

        [[nodiscard]] int get_reward() const {
            return reward;
        }

        // for every faint
        [[nodiscard]] int get_penalty() const {
            return penalty;
        }

        // until it is lost
        [[nodiscard]] int get_minutes() const {
            return minutes;
        }

        // as the game says it, empty when everyone may go
        [[nodiscard]] const std::string& get_requirement() const {
            return requirement;
        }

        [[nodiscard]] bool operator==(const quest_terms&) const = default;
    };
} // user_data

#endif //MHFU_APP_QUEST_TERMS_H
