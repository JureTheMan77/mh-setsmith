//
// What a hunter has to finish before something is sold or given.
//

#ifndef MHFU_APP_UNLOCK_RULE_H
#define MHFU_APP_UNLOCK_RULE_H

#include <utility>
#include <vector>

namespace user_data {
    class unlock_rule {
    private:
        //// these fields cannot be changed
        bool any;
        std::vector<int> quests;
        ////

    public:
        unlock_rule(const bool any, std::vector<int> quests)
            : any(any), quests(std::move(quests)) {
        }

        // one of the quests is enough
        [[nodiscard]] bool is_any() const {
            return any;
        }

        // never empty
        [[nodiscard]] const std::vector<int>& get_quests() const {
            return quests;
        }
    };
} // user_data

#endif //MHFU_APP_UNLOCK_RULE_H
