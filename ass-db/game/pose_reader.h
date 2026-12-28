//
// Where the bones of the hunter are in an animation.
//

#ifndef MHFU_ASS_DB_POSE_READER_H
#define MHFU_ASS_DB_POSE_READER_H

#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "animation_reader.h"
#include "skeleton_reader.h"

namespace game {
    // the animations every class shares come first, the ones of a class start here
    constexpr int first_class_animation = 1000;

    class hunter_poses {
    private:
        //// these fields cannot be changed
        std::vector<bone> bones;
        std::map<int, animation> animations;
        ////

        [[nodiscard]] bone_place place(const std::vector<const animation*>& layers, double unit, int id, std::size_t depth) const;

    public:
        // the model of the hunter and the animations of a weapon class, no blade hits in a shared one
        hunter_poses(const std::string& skeleton, const std::string& pack);

        // the root stays where it is, runtime_error when there is no such animation or bone
        [[nodiscard]] bone_place bone_at(int animation, double unit, int bone) const;
    };
}

#endif //MHFU_ASS_DB_POSE_READER_H
