//
// The bones of a monster as its model stands before any animation moves it.
//

#ifndef MHFU_ASS_DB_SKELETON_READER_H
#define MHFU_ASS_DB_SKELETON_READER_H

#include <array>
#include <map>
#include <string>

#include "monster.h"

namespace game {
    // how a bone lies in the monster
    struct bone_place {
        std::array<point, 3> turn; // rows of a rotation
        point origin;

        [[nodiscard]] point apply(const point& inside) const;
    };

    // by the number of the bone; package is a model file of the game, runtime_error when it holds no bones or they do not hang together
    [[nodiscard]] std::map<int, bone_place> read_skeleton(const std::string& package);
}

#endif //MHFU_ASS_DB_SKELETON_READER_H
