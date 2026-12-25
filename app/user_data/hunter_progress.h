//
// What decides which gear the game offers a hunter, read from a save.
//

#ifndef MHFU_APP_HUNTER_PROGRESS_H
#define MHFU_APP_HUNTER_PROGRESS_H

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace user_data {
    class hunter_progress {
    private:
        //// these fields cannot be changed
        std::vector<std::string> obtained;
        int level;
        ////

    public:
        hunter_progress(std::vector<std::string> obtained, const int level) : obtained(std::move(obtained)), level(level) {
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

        [[nodiscard]] bool operator==(const hunter_progress&) const = default;
    };
} // user_data

#endif //MHFU_APP_HUNTER_PROGRESS_H
