//
// What a hunter has done, read from a save: it decides which gear the game offers.
//

#ifndef MHFU_APP_HUNTER_PROGRESS_H
#define MHFU_APP_HUNTER_PROGRESS_H

#include <algorithm>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace user_data {
    class hunter_progress {
    private:
        //// these fields cannot be changed
        std::vector<std::string> obtained;
        int level;
        std::set<int> cleared;
        ////

    public:
        hunter_progress(std::vector<std::string> obtained, const int level, std::set<int> cleared = {}) : obtained(std::move(obtained)), level(level), cleared(std::move(cleared)) {
            std::ranges::sort(this->obtained);
        }

        // the materials the hunter has ever had, sorted
        [[nodiscard]] const std::vector<std::string>& get_obtained() const {
            return obtained;
        }

        // 0 to common::LAST_LEVEL, see common/felyne_quests.h
        [[nodiscard]] int get_level() const {
            return level;
        }

        // QUESTS.CLEAR_BIT of the cleared quests, empty when the save was read before the program knew them
        [[nodiscard]] const std::set<int>& get_cleared() const {
            return cleared;
        }

        [[nodiscard]] bool operator==(const hunter_progress&) const = default;
    };
} // user_data

#endif //MHFU_APP_HUNTER_PROGRESS_H
