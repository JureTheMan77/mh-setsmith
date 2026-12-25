//
// the village elder quests that open the stages of the Felyne beside the smithy
//

#ifndef MHFU_COMMON_FELYNE_QUESTS_H
#define MHFU_COMMON_FELYNE_QUESTS_H
#include <array>

namespace common {
    // the quest at index stage - 1 opens stages 1 to 3, stage 0 needs no quest
    constexpr std::array<int, 3> FELYNE_STAGE_QUESTS = {10104, 10302, 10501};

    // the progress level a save holds grows with these quests: 2, 4 and 6 open the stages, 14 is the last quest of all
    constexpr int LAST_LEVEL = 14;
    constexpr int LAST_QUEST = 3233;

    // the stage a hunter of a progress level sees
    constexpr int felyne_stage(const int level) {
        return level >= 6 ? 3 : level >= 4 ? 2 : level >= 2 ? 1 : 0;
    }
}

#endif //MHFU_COMMON_FELYNE_QUESTS_H
