//
// How high a hit of the hunter's weapon reaches.
//

#ifndef MHFU_ASS_DB_HIT_REACH_H
#define MHFU_ASS_DB_HIT_REACH_H

#include "loaded_module.h"
#include "pose_reader.h"

namespace game {
    // The highest point of the weapon above the ground while the hit lasts. record is the number of the hit in the table of the game,
    // unit is where in the animation it starts.
    [[nodiscard]] int hit_top(const loaded_module& task, const hunter_poses& poses, int record, int animation, int unit);
}

#endif //MHFU_ASS_DB_HIT_REACH_H
