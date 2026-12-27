#include "body_reader.h"

#include <cstdint>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

namespace {
    constexpr std::uint32_t body_table = 0x09BB3C70;
    constexpr std::uint32_t kind_record = 0x1D0;
    constexpr std::uint32_t sphere_record = 40;
    constexpr std::uint32_t overlay_address = 0x09D15100;
    constexpr std::size_t first_overlay = 6042;
    constexpr std::size_t first_model = 6058; // by kind
    constexpr int end_of_list = -1;
    constexpr int with_cut_tail = 0x7D; // only then the game skips the next ones
    constexpr int most_spheres = 80;
    constexpr int parts = 7;

    // the kinds with an overlay of their own, in the order of the files, and the ones that share it
    const std::vector<std::pair<int, std::vector<int>>> overlays = {
        {1, {1, 11, 37, 41, 42, 49}}, {2, {2, 36, 71}}, {7, {7, 50}}, {14, {14, 26, 43, 44}}, {15, {15, 45}}, {17, {17, 22, 47}}, {20, {20, 6, 38, 39}}, {21, {21, 46}}, {33, {33}},
        {40, {40, 78}}, {54, {54, 60, 64, 65}}, {55, {55}}, {58, {58}}, {59, {59}}, {75, {75, 76, 81, 88}}, {82, {82}}, {83, {83}}};

    std::optional<game::loaded_module> overlay_of(const game::subfile_reader& files, const int kind) {
        for (std::size_t number = 0; number < overlays.size(); number++) {
            const auto& [name, kinds] = overlays.at(number);
            for (const int one : kinds) {
                if (one == kind) {
                    return game::loaded_module::overlay(files(first_overlay + number), std::format("em{:02}.ovl", name), overlay_address);
                }
            }
        }
        return std::nullopt;
    }

    // the game passes a shot by the spheres with these flags
    bool can_be_hit(const game::loaded_module& module, const std::uint32_t at) {
        return (module.u8(at + 8) & 0x4) == 0 && (module.u8(at + 9) & 0xE) == 0 && (module.u8(at + 10) & 0xA) == 0 && (module.u8(at + 11) & 0x1) == 0;
    }

    game::point point_at(const game::loaded_module& module, const std::uint32_t at) {
        return {module.f32(at), module.f32(at + 4), module.f32(at + 8)};
    }
}

std::vector<game::body_sphere> game::read_body(const loaded_module& task, const subfile_reader& files, const int kind) {
    const std::optional<loaded_module> own = overlay_of(files, kind);
    const loaded_module& module = own ? *own : task;
    const std::map<int, bone_place> bones = read_skeleton(files(first_model + static_cast<std::size_t>(kind)));
    std::vector<body_sphere> out;
    std::uint32_t at = task.u32(body_table + kind_record * static_cast<std::uint32_t>(kind));
    for (int number = 0; module.s16(at) != end_of_list; number++, at += sphere_record) {
        if (number == most_spheres) {
            throw std::runtime_error(std::format("The list of spheres of monster {} has no end", kind));
        }
        if (module.s16(at) == with_cut_tail || !can_be_hit(module, at)) {
            continue;
        }
        const auto bone = bones.find(module.s16(at));
        const int shape = module.s16(at + 2);
        const int part = module.s16(at + 4);
        const double radius = module.f32(at + 12);
        if (bone == bones.end() || shape < 0 || shape > 1 || part < 0 || part >= parts || !(radius > 0 && radius < 1000)) {
            throw std::runtime_error(std::format("The sphere {} of monster {} is not one the game has", number, kind));
        }
        const point from = bone->second.apply(point_at(module, at + 16));
        out.push_back({part, radius, from, shape == 1 ? bone->second.apply(point_at(module, at + 28)) : from});
    }
    if (out.empty()) {
        throw std::runtime_error(std::format("Nothing hits monster {}", kind));
    }
    return out;
}
