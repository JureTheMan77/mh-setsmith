//
// The game's own code moves the monsters here, so this needs the ISO in SETSMITH_ISO.
//

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <functional>
#include <iostream>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "game/game_data.h"
#include "game/monster_fight.h"
#include "game/monster_files.h"
#include "in_parallel.h"
#include "iso/data_bin.h"
#include "iso/iso_image.h"

namespace {
    constexpr int skipped = 77;
    constexpr int five_minutes = 9000;
    constexpr double upright_swing = 377; // of a Great Sword
    constexpr double side_swing = 227;

    std::mutex reporting;
    int checks = 0;
    int failures = 0;

    void check(const bool ok, const std::string& what) {
        const std::scoped_lock lock(reporting);
        checks++;
        if (!ok) {
            failures++;
            std::cout << "FAIL " << what << "\n";
        }
    }

    // what the tests ask about, a test that throws fails alone
    void each(const std::vector<int>& kinds, const std::function<void(int)>& work) {
        tests::in_parallel(kinds.size(), [&](const std::size_t index) {
            try {
                work(kinds.at(index));
            }
            catch (const std::exception& error) {
                check(false, std::format("monster {} threw: {}", kinds.at(index), error.what()));
            }
        });
    }

    struct world {
        game::loaded_module eboot;
        game::loaded_module task;
        game::loaded_module sub;
        std::vector<int> kinds;
        std::map<int, int> maps;
        std::map<int, game::monster_files> files;

        [[nodiscard]] game::monster_fight fight(const int kind, const std::uint32_t seed = 1) const {
            return {{eboot, task, sub}, files.at(kind), {kind, maps.at(kind), seed}};
        }
    };

    world open(const std::filesystem::path& path) {
        const iso::iso_image image = iso::iso_image(path);
        const game::data data = game::read(image);
        const game::subfile_reader subfile = [&image](const std::size_t number) { return iso::data_bin::subfile(image, number); };
        world out{game::loaded_module::eboot(image.file("/PSP_GAME/SYSDIR/EBOOT.BIN")), game::loaded_module::overlay(subfile(50), "game_task.ovl", 0x09A5A580), game::loaded_module::overlay(subfile(55), "game_sub.ovl", 0x09C14280), {}, {}, {}};
        for (const game::monster& one : data.monsters) {
            out.kinds.push_back(one.kind);
            out.maps.emplace(one.kind, game::first_map_of(data.quests, one.kind));
            out.files.emplace(one.kind, game::read_monster_files(subfile, one.kind));
        }
        return out;
    }

    bool reaches(const game::monster_pose& pose, const std::size_t part, const double top) {
        const std::optional<game::part_height>& there = pose.parts.at(part);
        return there && there->low < top && there->high > 0;
    }

    std::string text_of(const game::monster_pose& pose) {
        std::string out = std::format("{}/{} {} {} {}", pose.group, pose.action, pose.state, pose.fighting, pose.near);
        for (const auto& part : pose.parts) {
            out += part ? std::format(" {}..{}", part->low, part->high) : " -";
        }
        return out;
    }

    bool is_near(const game::monster_pose& one, const game::monster_pose& other, const double most) {
        bool out = one.group == other.group && one.action == other.action && one.state == other.state && one.fighting == other.fighting;
        for (std::size_t part = 0; part < one.parts.size(); part++) {
            const auto& a = one.parts.at(part);
            const auto& b = other.parts.at(part);
            out &= a.has_value() == b.has_value() && (!a || (std::abs(a->low - b->low) < most && std::abs(a->high - b->high) < most));
        }
        return out;
    }

    bool refused(game::monster_fight& fight) {
        try {
            (void)fight.pose();
        }
        catch (const std::runtime_error&) {
            return true;
        }
        return false;
    }

    void everything_moves(const world& game) {
        check(game.kinds.size() == 59, std::format("{} monsters", game.kinds.size()));
        each(game.kinds, [&](const int kind) {
            game::monster_fight one = game.fight(kind);
            game::monster_fight same = game.fight(kind);
            game::monster_fight in_full = game.fight(kind);
            std::set<int> actions;
            bool parts = false;
            bool equal = true;
            bool exact = true;
            bool finite = true;
            for (int look = 0; look < 100; look++) {
                const game::monster_pose pose = one.look_after(30);
                equal &= text_of(pose) == text_of(same.look_after(30));
                for (int frame = 0; frame < 30; frame++) {
                    in_full.step_in_full();
                    actions.insert(in_full.get_action());
                }
                exact &= is_near(pose, in_full.pose(), kind == 80 ? 4 : 0.1);
                parts |= std::ranges::any_of(pose.parts, [](const auto& part) { return part.has_value(); });
                for (const auto& part : pose.parts) {
                    finite &= !part || (part->low < part->high && part->low > -5000 && part->high < 30000);
                }
            }
            check(parts, std::format("monster {} has a part somewhere", kind));
            check(finite, std::format("the heights of monster {} are ones a monster can have", kind));
            check(equal, std::format("monster {} does the same twice", kind));
            check(exact, std::format("a look at monster {} finds the pose it has with every frame in full", kind));
            // the ones of the sieges walk on
            const bool walks_on = std::ranges::contains(std::array{7, 50, 55, 58}, kind);
            check(walks_on || actions.size() >= 5, std::format("monster {} does {} things", kind, actions.size()));
        });
        const auto poses = [&](const std::uint32_t seed) {
            game::monster_fight fight = game.fight(1, seed);
            std::vector<int> out;
            for (int frame = 0; frame < 3000; frame++) {
                fight.step();
                out.push_back(fight.get_action());
            }
            return out;
        };
        check(poses(1) != poses(2), "another seed is another fight");
        game::monster_fight unsettled = game.fight(1);
        check(refused(unsettled), "there is no pose before the first frame");
        unsettled.step();
        for (int frame = 0; frame < game::frames_to_settle; frame++) {
            unsettled.step_in_full();
        }
        check(refused(unsettled), "there is none right after a gap");
        unsettled.step_in_full();
        check(!refused(unsettled), "there is one a moment later");
    }

    // the shares of five minutes, four fights of a quarter each
    struct shares {
        std::array<double, 7> upright{};
        std::array<double, 7> side{};
        double near = 0;
        double in_air = 0;
        double something_reached = 0;
    };

    shares shares_of(const world& game, const int kind) {
        shares out;
        int looks = 0;
        for (std::uint32_t seed = 1; seed <= 4; seed++) {
            game::monster_fight fight = game.fight(kind, seed);
            for (int frame = 0; frame < five_minutes / 4; frame += 15) {
                const game::monster_pose pose = fight.look_after(15);
                if (!pose.fighting) {
                    continue;
                }
                looks++;
                bool any = false;
                for (std::size_t part = 0; part < pose.parts.size(); part++) {
                    out.upright.at(part) += reaches(pose, part, upright_swing) ? 1 : 0;
                    out.side.at(part) += reaches(pose, part, side_swing) ? 1 : 0;
                    any |= reaches(pose, part, upright_swing);
                }
                out.something_reached += any ? 1 : 0;
                out.near += pose.near ? 1 : 0;
                out.in_air += pose.state == 2 ? 1 : 0;
            }
        }
        for (std::size_t part = 0; part < out.upright.size(); part++) {
            out.upright.at(part) /= looks;
            out.side.at(part) /= looks;
        }
        out.near /= looks;
        out.in_air /= looks;
        out.something_reached /= looks;
        return out;
    }

    void heights(const world& game) {
        const auto within = [](const double value, const double least, const double most, const std::string& what) {
            check(value >= least && value <= most, std::format("{}: {:.3f} is not from {} to {}", what, value, least, most));
        };
        each({2, 71, 1, 7, 50, 55, 58, 21, 6}, [&](const int kind) {
            const shares found = shares_of(game, kind);
            switch (kind) {
                case 2:
                    within(found.upright.at(0), 0.25, 0.45, "the head of Fatalis under the upright swing");
                    within(found.side.at(0), 0.15, found.upright.at(0), "the head of Fatalis under the side swing");
                    within(found.upright.at(2), 0.8, 1, "part 2 of Fatalis");
                    break;
                case 71: within(found.upright.at(0), 0, 0.3, "the head of White Fatalis"); break;
                case 1: within(found.in_air, 0.1, 0.35, "Rathian in the air"); break;
                case 21: within(found.near, 0.1, 0.5, "the hunter near Plesioth"); break;
                case 6: within(found.near, 0.85, 1, "the hunter near Yian Kut-Ku"); break;
                default: within(found.something_reached, 1, 1, std::format("something of monster {} in reach", kind)); break;
            }
        });
    }

    void broken_parts(const world& game) {
        game::monster_fight fight = game.fight(1);
        check(fight.get_part_count() >= 7, std::format("Rathian has {} parts", fight.get_part_count()));
        std::vector<int> lengths;
        bool head_low = true;
        int waited = 0;
        while (lengths.size() < 4 && waited < 20000) {
            if (!fight.can_be_broken()) {
                fight.step_in_full();
                waited++;
                continue;
            }
            fight.break_part(3);
            int length = 0;
            game::monster_pose pose = fight.look_after(1);
            while (fight.is_reacting()) {
                length++;
                // the fall itself takes a moment
                head_low &= lengths.empty() || length < 40 || length > 180 || reaches(pose, 0, side_swing);
                pose = fight.look_after(1);
            }
            lengths.push_back(length);
        }
        check(lengths.size() == 4, std::format("Rathian was hit {} times", lengths.size()));
        check(!lengths.empty() && lengths.front() >= 50 && lengths.front() <= 70, std::format("the first time Rathian flinches for {} frames", lengths.empty() ? 0 : lengths.front()));
        for (std::size_t number = 1; number < lengths.size(); number++) {
            check(lengths.at(number) >= 205 && lengths.at(number) <= 235, std::format("time {} Rathian falls for {} frames", number + 1, lengths.at(number)));
        }
        check(head_low, "the head of a fallen Rathian is in reach");
    }

    void hunting_places(const world& game) {
        const std::vector<game::quest> quests = {{1, "a", 5, {1}}, {2, "b", 3, {2, 1}}, {3, "c", 1, {}}};
        check(game::first_map_of(quests, 1) == 3 && game::first_map_of(quests, 2) == 3 && game::first_map_of(quests, 9) == 0, "the least map of a kind");
        // the tower, the castle, the mountain, and nobody asks for King Shakalaka
        check(game.maps.at(71) == 15 && game.maps.at(2) == 7 && game.maps.at(88) == 23 && game.maps.at(79) == 0, "the maps of the game");
    }

    void wrong_modules(const world& game) {
        game::monster_files none = game.files.at(1);
        none.overlay.reset();
        bool thrown = false;
        try {
            game::monster_fight fight({game.eboot, game.task, game.sub}, none, {1, game.maps.at(1), 1});
            for (int frame = 0; frame < 100; frame++) {
                fight.step();
            }
        }
        catch (const std::runtime_error&) {
            thrown = true;
        }
        check(thrown, "a monster without its code is an error");
    }
}

int main() {
    const char* const path = std::getenv("SETSMITH_ISO");
    if (path == nullptr || !std::filesystem::is_regular_file(path)) {
        std::cout << "SKIPPED, SETSMITH_ISO names no file\n";
        return skipped;
    }
    const world game = open(path);
    const std::vector<std::pair<std::string, std::function<void(const world&)>>> tests = {{"everything moves", everything_moves}, {"heights", heights}, {"broken parts", broken_parts}, {"hunting places", hunting_places}, {"wrong modules", wrong_modules}};
    for (const auto& [name, test] : tests) {
        try {
            test(game);
        }
        catch (const std::exception& error) {
            check(false, name + " threw " + error.what());
        }
    }
    std::cout << checks - failures << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
