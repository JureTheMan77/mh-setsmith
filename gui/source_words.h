//
// The words for the ways an item is obtained.
//

#ifndef SETSMITH_SOURCE_WORDS_H
#define SETSMITH_SOURCE_WORDS_H

#include <QString>

#include "reference/quest_reward.h"
#include "reference/source_way.h"

namespace source_words {
    // the heading above the sources of one way
    [[nodiscard]] QString way_name(user_data::source_way way);

    // the heading of a reward on the panel of its quest
    [[nodiscard]] QString reward_name(const user_data::quest_reward& reward);

    // what the reward waits for in a row, empty for the main one
    [[nodiscard]] QString reward_note(const user_data::quest_reward& reward);

    // "×3"
    [[nodiscard]] QString amount(int amount);

    // "12%"
    [[nodiscard]] QString chance(int percent);

    // the same for a row of a reward, "Always" for the one everybody gets
    // in percent, 100 for the sure one
    [[nodiscard]] int share(const user_data::quest_reward& reward, const user_data::chance_row& row);
    [[nodiscard]] QString chance(const user_data::quest_reward& reward, const user_data::chance_row& row);
}

#endif //SETSMITH_SOURCE_WORDS_H
