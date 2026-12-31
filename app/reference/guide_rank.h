//
// What decides which items a quest, a monster or a zone gives.
//

#ifndef MHFU_APP_GUIDE_RANK_H
#define MHFU_APP_GUIDE_RANK_H

namespace user_data {
    // first are the quests of the guild with one and two stars, the last two are ranks of their own
    enum class guide_rank { first, low, high, g, treasure, training };
} // user_data

#endif //MHFU_APP_GUIDE_RANK_H
