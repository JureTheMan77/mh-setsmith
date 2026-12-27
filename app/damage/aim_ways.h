//
// The straight ways on which a hunter on the ground can reach the body of a monster.
//

#ifndef MHFU_APP_AIM_WAYS_H
#define MHFU_APP_AIM_WAYS_H

#include <vector>

#include "body_sphere.h"
#include "point.h"

namespace user_data {
    struct way {
        point from;
        point direction; // of length 1
    };

    // Through every sphere at the given heights, in its radius above the middle, from so many sides. They start in the sphere, a shot or a lance begins before that.
    [[nodiscard]] std::vector<way> ways_to(const std::vector<body_sphere>& body, int around, const std::vector<double>& heights);
} // user_data

#endif //MHFU_APP_AIM_WAYS_H
