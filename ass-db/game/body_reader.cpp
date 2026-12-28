#include "body_reader.h"

#include <cstdint>
#include <format>
#include <map>
#include <stdexcept>

#include "skeleton_reader.h"

namespace {
    game::point point_at(const game::loaded_module& module, const std::uint32_t at) {
        return {module.f32(at), module.f32(at + 4), module.f32(at + 8)};
    }
}

std::vector<game::body_sphere> game::read_body(const loaded_module& task, const monster_files& files, const int kind) {
    const loaded_module& module = sphere_module(task, files);
    const std::map<int, bone_place> bones = read_skeleton(files.model);
    std::vector<body_sphere> out;
    for (const auto& [at, part] : read_sphere_records(task, files, kind)) {
        const auto bone = bones.find(module.s16(at));
        const int shape = module.s16(at + 2);
        const double radius = module.f32(at + 12);
        if (bone == bones.end() || shape < 0 || shape > 1 || !(radius > 0 && radius < 1000)) {
            throw std::runtime_error(std::format("The sphere at {:#x} of monster {} is not one the game has", at, kind));
        }
        const point from = bone->second.apply(point_at(module, at + 16));
        out.push_back({part, radius, from, shape == 1 ? bone->second.apply(point_at(module, at + 28)) : from});
    }
    return out;
}
