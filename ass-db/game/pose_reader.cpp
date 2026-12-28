#include "pose_reader.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <numbers>
#include <stdexcept>

namespace {
    // the arms have an animation of their own
    constexpr int to_arms = 100;

    constexpr std::uint32_t first_angle = 0x8;
    constexpr std::uint32_t first_origin = 0x40;
    constexpr double angle = std::numbers::pi / 8192;
    constexpr double length = 1.0 / 16;

    // a cubic curve between two keys with the slopes they give
    double value_at(const std::vector<game::animation_key>& keys, const double unit) {
        const auto next = std::ranges::find_if(keys, [&](const game::animation_key& key) { return key.unit > unit; });
        if (next == keys.begin()) {
            return keys.front().value;
        }
        const game::animation_key& from = *std::prev(next);
        if (next == keys.end()) {
            return from.value;
        }
        const double span = next->unit - from.unit;
        const double x = (unit - from.unit) / span;
        const double weight = 2 * x * x * x - 3 * x * x + 1;
        return from.value * weight + next->value * (1 - weight) + (from.after * (x * x * x - 2 * x * x + x) + next->before * (x * x * x - x * x)) * span;
    }

    void move(game::bone& one, const std::vector<game::animation_track>& tracks, const double unit) {
        for (const game::animation_track& track : tracks) {
            if (track.keys.empty()) {
                continue;
            }
            for (std::size_t axis = 0; axis < 3; axis++) {
                if (track.channel == first_angle << axis) {
                    one.angles.at(axis) = value_at(track.keys, unit) * angle;
                }
                else if (track.channel == first_origin << axis) {
                    one.origin.at(axis) = value_at(track.keys, unit) * length;
                }
            }
        }
    }
}

game::hunter_poses::hunter_poses(const std::string& skeleton, const std::string& pack) : bones(read_bones(skeleton)) {
    for (const auto& [number, start] : find_animations(pack, first_class_animation)) {
        animations.emplace(number, read_animation(pack, start));
    }
}

game::bone_place game::hunter_poses::bone_at(const int animation, const double unit, const int bone) const {
    std::vector<const game::animation*> layers;
    for (const int number : {animation, animation + to_arms}) {
        const auto found = animations.find(number);
        if (found != animations.end()) {
            layers.push_back(&found->second);
        }
        else if (number == animation) {
            throw std::runtime_error(std::format("There is no animation {}", animation));
        }
    }
    return place(layers, unit, bone, 0);
}

game::bone_place game::hunter_poses::place(const std::vector<const animation*>& layers, const double unit, const int id, const std::size_t depth) const {
    const auto found = std::ranges::find(bones, id, &bone::id);
    if (found == bones.end() || depth > bones.size()) {
        throw std::runtime_error(std::format("The bone {} of the hunter hangs on nothing", id));
    }
    // the layers share the bones out one after the other
    bone now = *found;
    auto number = static_cast<std::size_t>(found - bones.begin());
    for (const animation* layer : layers) {
        if (number < layer->size()) {
            move(now, layer->at(number), unit);
            break;
        }
        number -= layer->size();
    }
    const bone_place own = place_of(now.angles, now.origin);
    return now.parent < 0 ? own : place(layers, unit, now.parent, depth + 1).around(own);
}
