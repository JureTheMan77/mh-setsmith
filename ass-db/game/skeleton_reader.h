//
// The bones of a model as it stands before any animation moves it.
//

#ifndef MHFU_ASS_DB_SKELETON_READER_H
#define MHFU_ASS_DB_SKELETON_READER_H

#include <array>
#include <map>
#include <string>
#include <vector>

#include "monster.h"

namespace game {
    // how a bone lies in the model
    struct bone_place {
        std::array<point, 3> turn; // rows of a rotation
        point origin;

        [[nodiscard]] point apply(const point& inside) const;
        // the place of something that lies in this bone
        [[nodiscard]] bone_place around(const bone_place& inside) const;
    };

    // the angles turn around x first, then y and z
    [[nodiscard]] bone_place place_of(const point& angles, const point& origin);

    struct bone {
        int id;
        int parent; // -1 for the root
        point angles; // both in the parent
        point origin;
    };

    // package is a model file of the game; in its order, which is the one of the tracks of an animation; runtime_error when it holds no bones
    [[nodiscard]] std::vector<bone> read_bones(const std::string& package);

    // by the number of the bone, runtime_error when they do not hang together
    [[nodiscard]] std::map<int, bone_place> read_skeleton(const std::string& package);
}

#endif //MHFU_ASS_DB_SKELETON_READER_H
