#include "hunter_moves.h"

#include <string>

#include "move_list.h"
#include "pose_reader.h"

namespace {
    constexpr std::size_t shared_animation_subfile = 60;
    constexpr int weapon_classes = 11;
}

game::hunter_moves game::read_hunter_moves(const code_modules& modules, const subfile_reader& subfile) {
    const std::string skeleton = subfile(hunter_skeleton_subfile);
    hunter_moves out;
    pose_packs poses;
    out.animations.emplace(shared_animations, read_animation_lengths(subfile(shared_animation_subfile), 0));
    for (int weapon_class = 0; weapon_class < weapon_classes; weapon_class++) {
        const std::string own = subfile(first_animation_subfile + static_cast<std::size_t>(weapon_class));
        out.animations.emplace(weapon_class, read_animation_lengths(own, first_class_animation));
        poses.emplace(weapon_class, hunter_poses(skeleton, own));
    }
    out.moves = read_moves(modules, out.animations, poses, move_sources());
    return out;
}
