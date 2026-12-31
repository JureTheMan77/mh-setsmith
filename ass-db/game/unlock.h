//
// The quests a hunter has to finish before something is there.
//

#ifndef MHFU_ASS_DB_UNLOCK_H
#define MHFU_ASS_DB_UNLOCK_H

#include <compare>
#include <vector>

namespace game {
    // without quests it is there from the start
    struct unlock {
        bool any = false; // one of the quests is enough
        std::vector<int> quests;

        auto operator<=>(const unlock&) const = default;
    };
}

#endif //MHFU_ASS_DB_UNLOCK_H
