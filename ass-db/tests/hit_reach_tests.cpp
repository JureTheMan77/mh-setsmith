//
// How high the hits of the hunter reach, read from the ISO in SETSMITH_ISO.
//

#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <functional>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "game/animation_reader.h"
#include "game/hunter_moves.h"
#include "game/loaded_module.h"
#include "game/move_list.h"
#include "game/pose_reader.h"
#include "iso/data_bin.h"
#include "iso/iso_image.h"

namespace {
    constexpr int skipped = 77;
    constexpr int hand = 14; // a bone
    int checks = 0;
    int failures = 0;

    void check(const bool ok, const std::string& what) {
        checks++;
        if (!ok) {
            failures++;
            std::cout << "FAIL " << what << "\n";
        }
    }

    struct expected_top {
        int weapon_class;
        std::string move;
        std::size_t hit;
        int top;
    };

    void tops(const std::vector<game::move>& moves) {
        // from a second calculation that shares no code with this one
        const std::vector<expected_top> expected = {
            {0, "slash_0", 0, 377}, {0, "side", 0, 227}, {2, "second_swing", 0, 271}, {2, "release_2", 1, 200}, {3, "thrust", 0, 124}, {3, "up", 0, 292},
            {4, "side", 0, 202}, {9, "thrust", 0, 124}, {9, "slam", 0, 416}, {8, "pound", 1, 200},
        };
        for (const expected_top& one : expected) {
            for (const game::move& move : moves) {
                if (move.weapon_class == one.weapon_class && move.name == one.move) {
                    const std::optional<int> top = move.hits.at(one.hit).top;
                    check(top && std::abs(*top - one.top) <= 1, std::format("hit {} of {} of class {} reaches {} and not {}", one.hit, one.move, one.weapon_class, top.value_or(-1), one.top));
                }
            }
        }
        int blades = 0;
        for (const game::move& move : moves) {
            for (const game::move_hit& hit : move.hits) {
                if (hit.kind == game::hit_kind::blade) {
                    blades++;
                    check(hit.top && *hit.top > 80 && *hit.top < 500, std::format("a hit of {} of class {} reaches {}", move.name, move.weapon_class, hit.top.value_or(-1)));
                }
                else {
                    check(!hit.top, std::format("a shot of {} of class {} has no height", move.name, move.weapon_class));
                }
            }
        }
        check(blades == 153, std::format("{} hits with a blade", blades));
    }

    bool refused(const std::function<void()>& work) {
        try {
            work();
        }
        catch (const std::runtime_error&) {
            return true;
        }
        return false;
    }

    void broken_files(const iso::iso_image& image) {
        const std::string skeleton = iso::data_bin::subfile(image, game::hunter_skeleton_subfile);
        const std::string pack = iso::data_bin::subfile(image, game::first_animation_subfile);
        const int animation = game::find_animations(pack, game::first_class_animation).begin()->first;
        const game::hunter_poses poses(skeleton, pack);
        check(!refused([&] { (void)poses.bone_at(animation, 0, hand); }), "the hand of the hunter");
        check(refused([&] { (void)poses.bone_at(99999, 0, hand); }), "an animation that is not there");
        check(refused([&] { (void)poses.bone_at(animation, 0, 77); }), "a bone that is not there");
        check(refused([&] { (void)game::hunter_poses(std::string(400, '\0'), pack); }), "a file without bones");
        check(refused([&] { (void)game::hunter_poses(skeleton.substr(0, skeleton.size() / 2), pack); }), "bones cut off");
        // a bone that hangs on itself
        const std::string record("\x01\0\0\x40", 4);
        std::string looped = skeleton;
        for (std::size_t at = looped.find(record); at != std::string::npos; at = looped.find(record, at + 1)) {
            if (looped.at(at + 12) == hand) {
                looped.at(at + 16) = hand;
            }
        }
        check(looped != skeleton, "the bone of the hand is found");
        check(refused([&] { (void)game::hunter_poses(looped, pack).bone_at(animation, 0, hand); }), "a bone that hangs on itself");
    }
}

int main() {
    const char* const path = std::getenv("SETSMITH_ISO");
    if (path == nullptr || !std::filesystem::is_regular_file(path)) {
        std::cout << "SKIPPED, SETSMITH_ISO names no file\n";
        return skipped;
    }
    const iso::iso_image image{std::filesystem::path(path)};
    const auto subfile = [&](const std::size_t number) { return iso::data_bin::subfile(image, number); };
    const game::loaded_module eboot = game::loaded_module::eboot(image.file("/PSP_GAME/SYSDIR/EBOOT.BIN"));
    const game::loaded_module task = game::loaded_module::overlay(subfile(50), "game_task.ovl", 0x09A5A580);
    const game::loaded_module sub = game::loaded_module::overlay(subfile(55), "game_sub.ovl", 0x09C14280);
    tops(game::read_hunter_moves({eboot, task, sub}, subfile).moves);
    broken_files(image);
    std::cout << checks - failures << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
