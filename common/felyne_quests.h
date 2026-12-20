//
// the village elder quests that open the stages of the Felyne beside the smithy
//

#ifndef MHFU_COMMON_FELYNE_QUESTS_H
#define MHFU_COMMON_FELYNE_QUESTS_H
#include <array>

namespace common {
    // the quest at index stage - 1 opens stages 1 to 3, stage 0 needs no quest
    constexpr std::array<int, 3> FELYNE_STAGE_QUESTS = {10104, 10302, 10501};
}

#endif //MHFU_COMMON_FELYNE_QUESTS_H
