//
// The words for the ranks and the places of the quests.
//

#ifndef SETSMITH_RANK_WORDS_H
#define SETSMITH_RANK_WORDS_H

#include <QString>

#include "reference/guide_rank.h"
#include "reference/quest_sign.h"
#include "reference/rank_filter.h"

namespace rank_words {
    [[nodiscard]] QString filter_name(user_data::rank_filter filter);

    [[nodiscard]] QString rank_name(user_data::guide_rank rank);

    // above a column of a table
    [[nodiscard]] QString short_name(user_data::guide_rank rank);

    // the heading above the quests of one section
    [[nodiscard]] QString section_name(user_data::quest_section section);

    // "★4" or "G2", empty for quests the game does not order by stars
    [[nodiscard]] QString stars(const user_data::quest_sign& sign);

    // "Village ★4", "Guild G2" or "Training"
    [[nodiscard]] QString place(const user_data::quest_sign& sign);
}

#endif //SETSMITH_RANK_WORDS_H
