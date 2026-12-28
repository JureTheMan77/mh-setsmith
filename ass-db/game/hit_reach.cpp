#include "hit_reach.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {
    constexpr std::uint32_t hit_table = 0x09BF7168;
    constexpr std::uint32_t hit_record = 24;
    constexpr std::uint32_t lasts_at = 1;
    constexpr std::uint32_t shape_at = 10;
    constexpr int units_in_frame = 2; // the game never sees the ones between

    // the shapes: a list of spheres and capsules for every number, each on a bone
    constexpr std::uint32_t shape_table = 0x09BF7118;
    constexpr std::uint32_t shape_record = 40;
    constexpr int end_of_shapes = -1;
    constexpr std::uint32_t most_shapes = 32;

    // two places that are no bones: a hand turned a little more, 0x09B64300, and the ground under the hunter
    constexpr int right_hand = 14;
    constexpr int turned_hand = 126;
    constexpr int on_the_ground = 127;
    constexpr game::point turn_of_hand = {0.06282996, -0.5410521, -3.0473452};

    struct shape {
        int bone;
        double radius;
        std::vector<game::point> ends;
    };

    game::point point_at(const game::loaded_module& task, const std::uint32_t at) {
        return {task.f32(at), task.f32(at + 4), task.f32(at + 8)};
    }

    std::vector<shape> shapes_of(const game::loaded_module& task, const int number) {
        std::vector<shape> out;
        const std::uint32_t list = task.u32(shape_table + 4 * static_cast<std::uint32_t>(number));
        for (std::uint32_t at = list; task.s16(at) != end_of_shapes; at += shape_record) {
            if (out.size() == most_shapes) {
                throw std::runtime_error(std::format("The shapes at {:#x} have no end", list));
            }
            shape one{task.s16(at), task.f32(at + 12), {point_at(task, at + 16)}};
            if (task.s16(at + 2) == 1) {
                one.ends.push_back(point_at(task, at + 28));
            }
            out.push_back(std::move(one));
        }
        return out;
    }

    game::bone_place place_of(const game::hunter_poses& poses, const int animation, const int unit, const int bone) {
        switch (bone) {
            case on_the_ground: return game::place_of({}, {});
            case turned_hand: return poses.bone_at(animation, unit, right_hand).around(game::place_of(turn_of_hand, {}));
            default: return poses.bone_at(animation, unit, bone);
        }
    }
}

int game::hit_top(const loaded_module& task, const hunter_poses& poses, const int record, const int animation, const int unit) {
    const std::uint32_t hit = hit_table + hit_record * static_cast<std::uint32_t>(record);
    const std::vector<shape> shapes = shapes_of(task, task.u8(hit + shape_at));
    if (shapes.empty()) {
        throw std::runtime_error(std::format("The hit {} has no shape", record));
    }
    double top = std::numeric_limits<double>::lowest();
    for (int now = unit; now <= unit + std::max(task.u8(hit + lasts_at), units_in_frame); now += units_in_frame) {
        for (const shape& one : shapes) {
            const bone_place place = ::place_of(poses, animation, now, one.bone);
            for (const point& end : one.ends) {
                top = std::max(top, place.apply(end).at(1) + one.radius);
            }
        }
    }
    return static_cast<int>(std::lround(top));
}
