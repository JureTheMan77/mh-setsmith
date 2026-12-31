//
// The game's own code moves the monsters here, so this needs the ISO in SETSMITH_ISO and what the import made of it in SETSMITH_DB.
//

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <numeric>
#include <optional>
#include <ranges>
#include <set>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "common/sqlite_database.h"
#include "common/sqlite_statement.h"
#include "game/body_reader.h"
#include "game/game_data.h"
#include "game/monster_attacks.h"
#include "game/monster_fight.h"
#include "game/monster_files.h"
#include "game/monster_motion.h"
#include "game/monster_quests.h"
#include "game/quest_content.h"
#include "in_parallel.h"
#include "iso/data_bin.h"
#include "iso/iso_image.h"

namespace game {
    // asks the game itself whether an attack hits a hunter that stands somewhere
    class attack_judge {
    public:
        explicit attack_judge(monster_fight& fight) : fight(fight) {
            fight.machine.hook(damage_hunter, [this](allegrex::machine&) { hit = true; });
            for (const std::uint32_t effect : {0x09C3DC90U, 0x09C27260U}) {
                fight.machine.hook(effect, [](allegrex::machine& machine) { machine.reg(2) = 0; });
            }
        }

        [[nodiscard]] std::vector<std::uint32_t> attacks() const { return fight.attacks_in(2); }
        [[nodiscard]] monster_attack attack_at(const std::uint32_t address) { return fight.attack_at(address); }
        [[nodiscard]] std::array<double, 2> monster_place() const { return {fight.field<float>(0x200), fight.field<float>(0x208)}; }

        // it flies or lies on its own, no bone carries it
        [[nodiscard]] bool is_shot(const std::uint32_t address) const {
            return fight.machine.read<std::int16_t>(fight.machine.read<std::uint32_t>(address + 0x34)) >= 0x7D;
        }

        [[nodiscard]] bool hits(const std::uint32_t attack, const double x, const double z) {
            constexpr std::uint32_t hunter = 0x0B000000;
            for (const auto& [ball, height] : {std::pair{0x4A0U, 90.0F}, std::pair{0x4C0U, 50.0F}}) {
                fight.machine.write<float>(hunter + ball, static_cast<float>(x));
                fight.machine.write<float>(hunter + ball + 4, height);
                fight.machine.write<float>(hunter + ball + 8, static_cast<float>(z));
                fight.machine.write<float>(hunter + ball + 0x10, 40);
            }
            hit = false;
            (void)fight.machine.call(try_hunter, {attack, fight.monster, hunter}, 1'000'000);
            return hit;
        }

    private:
        static constexpr std::uint32_t try_hunter = 0x09C3D640;
        static constexpr std::uint32_t damage_hunter = 0x09C3DEF0;

        monster_fight& fight;
        bool hit = false;
    };
}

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
        std::map<int, std::vector<game::monster_place>> places;
        std::map<int, game::monster_files> files;
        std::vector<game::monster> monsters;
        std::vector<game::quest_content> quests;
        std::string quest_file; // of quest 10101
        std::map<int, game::monster_source> grounded; // all but the giants

        // Vespoid Queen only fights in the last of its places
        [[nodiscard]] game::monster_fight fight(const int kind, const std::uint32_t seed = 1, const double distance = 200) const {
            return {{eboot, task, sub}, files.at(kind), {.kind = kind, .place = kind == 80 ? places.at(kind).back() : places.at(kind).front(), .seed = seed, .distance = distance}};
        }
    };

    // what the import has written about the fights, all of them again would take minutes
    void add_fights(std::vector<game::monster>& monsters, const std::filesystem::path& path) {
        const common::sqlite_database database = common::sqlite_database::open_read_only(path);
        // MONSTER_STANCE.PHASE
        constexpr int calm = 0;
        constexpr int rage = 1;
        constexpr int reaction = 2;
        constexpr int statuses = 3;
        std::map<std::array<int, 4>, std::vector<game::body_stance>> stances; // by monster, hard, phase and broken
        common::sqlite_statement rows = database.prepare("SELECT MONSTER_ID, HARD, PHASE, BROKEN, FRAMES, NEAR, LOW_0, LOW_1, LOW_2, LOW_3, LOW_4, LOW_5, LOW_6 FROM MONSTER_STANCE ORDER BY MONSTER_ID, HARD, PHASE, BROKEN, POSITION");
        while (rows.step()) {
            game::body_stance one{rows.column_int(4), rows.column_int(5) != 0, {}};
            for (std::size_t part = 0; part < one.low.size(); part++) {
                const int column = 6 + static_cast<int>(part);
                one.low.at(part) = rows.column_is_null(column) ? game::out_of_reach : rows.column_int(column);
            }
            stances[{rows.column_int(0), rows.column_int(1), rows.column_int(2), rows.column_int(3)}].push_back(one);
        }
        std::map<int, std::map<std::array<bool, 3>, std::vector<game::attack_contact>>> contacts; // by enraged, hard and far, as the import has them
        common::sqlite_statement attacks = database.prepare("SELECT MONSTER_ID, HARD, ENRAGED, FAR, PART, KIND, PUSH, NEEDS_GUARD_INC, FRAMES, AWAY, COUNT, MIGHT FROM MONSTER_ATTACK ORDER BY MONSTER_ID, HARD, ENRAGED, FAR, PART, POSITION");
        while (attacks.step()) {
            contacts[attacks.column_int(0)][{attacks.column_int(2) != 0, attacks.column_int(1) != 0, attacks.column_int(3) != 0}].push_back({attacks.column_int(4), attacks.column_int(5), attacks.column_int(6), attacks.column_int(7) != 0, attacks.column_int(8),
                                                                                                                                          attacks.column_is_null(9) ? std::nullopt : std::optional(attacks.column_int(9)), attacks.column_double(10), attacks.column_double(11)});
        }
        for (game::monster& one : monsters) {
            one.fought = true;
            const auto of = [&](const int hard, const int phase, const int broken = -1) { return stances[{one.kind, hard, phase, broken}]; };
            one.stances = of(0, calm);
            one.hard_stances = of(1, calm);
            one.angry_stances = of(0, rage);
            one.hard_angry_stances = of(1, rage);
            for (game::monster_status& status : one.statuses) {
                status.stances = of(0, statuses + std::to_underlying(status.kind));
            }
            common::sqlite_statement lengths = database.prepare("SELECT STATUS, LENGTH, RAISED FROM MONSTER_STATUS WHERE MONSTER_ID = ?");
            lengths.bind(1, one.kind);
            while (lengths.step()) {
                const std::string name = lengths.column_text(0);
                const game::status kind = name == "paralysis" ? game::status::paralysis : name == "stun" ? game::status::stun : game::status::sleep;
                game::monster_status& status = *std::ranges::find(one.statuses, kind, &game::monster_status::kind);
                status.length = lengths.column_int(1);
                status.raised = lengths.column_double(2);
            }
            common::sqlite_statement breaks = database.prepare("SELECT PART, HEALTH, FRAMES FROM MONSTER_BREAK WHERE MONSTER_ID = ? ORDER BY PART");
            breaks.bind(1, one.kind);
            while (breaks.step()) {
                one.breaks.push_back({breaks.column_int(0), breaks.column_int(1), breaks.column_int(2), of(0, reaction, breaks.column_int(0))});
            }
            common::sqlite_statement body = database.prepare("SELECT PART, COUNTED, RADIUS, FROM_X, FROM_Y, FROM_Z, TO_X, TO_Y, TO_Z FROM MONSTER_BODY WHERE MONSTER_ID = ? ORDER BY POSITION");
            body.bind(1, one.kind);
            while (body.step()) {
                const auto point_from = [&](const int column) { return game::point{body.column_double(column), body.column_double(column + 1), body.column_double(column + 2)}; };
                one.body.push_back({body.column_int(0), body.column_int(1), body.column_double(2), point_from(3), point_from(6)});
            }
            // a watched fight without a row has no attack
            auto& mine = contacts[one.kind];
            for (const bool hard : {false, true}) {
                for (const bool enraged : {false, true}) {
                    if (!of(hard ? 1 : 0, enraged ? rage : calm).empty()) {
                        mine[{enraged, hard, false}];
                        mine[{enraged, hard, true}];
                    }
                }
            }
            for (auto& [when, all] : mine) {
                one.contacts.push_back({when.at(1), when.at(0), when.at(2), std::move(all)});
            }
        }
    }

    world open(const std::filesystem::path& path, const std::filesystem::path& imported) {
        const iso::iso_image image = iso::iso_image(path);
        game::data data = game::read_tables(image);
        add_fights(data.monsters, imported);
        const game::subfile_reader subfile = [&image](const std::size_t number) { return iso::data_bin::subfile(image, number); };
        world out{game::loaded_module::eboot(image.file("/PSP_GAME/SYSDIR/EBOOT.BIN")), game::loaded_module::overlay(subfile(50), "game_task.ovl", 0x09A5A580), game::loaded_module::overlay(subfile(55), "game_sub.ovl", 0x09C14280), {}, {}, {}, data.monsters, {}, {}, {}};
        std::set<int> ids;
        for (const game::quest& one : data.quests) {
            if (ids.insert(one.id).second) {
                out.quests.push_back(game::read_quest(out.eboot, one.id, subfile(game::quest_subfile_of(out.eboot, one.id))));
            }
        }
        out.quest_file = subfile(game::quest_subfile_of(out.eboot, 10101));
        for (const game::monster& one : data.monsters) {
            out.kinds.push_back(one.kind);
            out.places.emplace(one.kind, game::places_of(out.quests, one.kind));
            out.files.emplace(one.kind, game::read_monster_files(subfile, one.kind));
            if (game::can_be_followed(one.kind)) {
                game::monster_source source = {out.files.at(one.kind), out.places.at(one.kind)};
                game::lay_grounds(source, subfile);
                out.grounded.emplace(one.kind, std::move(source));
            }
        }
        return out;
    }

    bool reaches(const game::monster_pose& pose, const std::size_t part, const double top) {
        const std::optional<game::part_height>& there = pose.parts.at(part);
        return there && there->low < top && there->high > 0;
    }

    std::string error_of(const std::function<void()>& work) {
        try {
            work();
        }
        catch (const std::runtime_error& error) {
            return error.what();
        }
        return "";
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
            const game::attack_judge judge(in_full);
            bool shot = false; // it does not start from the same place without the skeleton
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
                    shot |= std::ranges::any_of(judge.attacks(), [&](const std::uint32_t address) { return judge.is_shot(address); });
                }
                exact &= shot || is_near(pose, in_full.pose(), kind == 80 ? 4 : 0.1);
                parts |= std::ranges::any_of(pose.parts, [](const auto& part) { return part.has_value(); });
                for (const auto& part : pose.parts) {
                    finite &= !part || (part->low < part->high && part->low > -5000 && part->high < 30000);
                }
            }
            check(parts, std::format("monster {} has a part somewhere", kind));
            check(finite, std::format("the heights of monster {} are ones a monster can have", kind));
            check(equal, std::format("monster {} does the same twice", kind));
            check(exact, std::format("a look at monster {} finds the pose it has with every frame in full, as long as nothing flies", kind));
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
                case 21: within(found.near, 0.1, 0.6, "the hunter near Plesioth"); break;
                case 6: within(found.near, 0.85, 1, "the hunter near Yian Kut-Ku"); break;
                default: within(found.something_reached, 1, 1, std::format("something of monster {} in reach", kind)); break;
            }
        });
    }

    // seen from the monster: it looks along z and stands at a height of 0
    void bodies(const world& game) {
        const auto ball = [](const double x) { return std::vector{game::body_sphere{0, 0, 10, {x, 0, 0}, {x, 0, 0}}}; };
        check(game::most_usual({ball(0), ball(90), ball(100), ball(110), ball(500)}) == ball(100), "the most usual body is the nearest to all the others");
        check(!error_of([] { (void)game::most_usual({}); }).empty(), "without a body none is usual");
        each({1, 77, 76}, [&](const int kind) {
            game::monster_fight fight = game.fight(kind);
            for (int frame = 0; frame < 200; frame++) {
                fight.step_in_full();
            }
            const std::vector<game::body_sphere> body = fight.body();
            if (kind == 1) {
                const auto counted_by = [&](const int part) { return body | std::views::filter([&](const game::body_sphere& one) { return one.part == part; }) | std::views::transform(&game::body_sphere::counted) | std::ranges::to<std::multiset>(); };
                check(counted_by(0) == std::multiset{6} && counted_by(4) == std::multiset{7, 7, 7} && counted_by(6) == std::multiset{3, 3, 3, 4, 4, 4}, "the head, the tail and the legs of Rathian wear down other healths");
            }
            const game::body_places places = fight.places();
            const double size = kind == 1 ? 1 : kind == 77 ? 1.4 : 1.5;
            const double first = kind == 1 ? 25 : kind == 77 ? 90 : 170; // of its table
            check(std::abs(body.front().radius - size * first) < 0.01, std::format("the first ball of monster {} has a radius of {}", kind, body.front().radius));
            const auto apart = [](const game::point& one, const double x, const double z) { return std::hypot(one.at(0) - x, one.at(2) - z); };
            for (const game::part_place& part : places.parts | std::views::filter([](const auto& one) { return one.has_value(); }) | std::views::transform([](const auto& one) { return *one; })) {
                const double from_monster = std::hypot(part.x - places.x, part.z - places.z);
                check(std::ranges::any_of(body, [&](const game::body_sphere& one) {
                    const game::point middle = {std::midpoint(one.from.at(0), one.to.at(0)), 0, std::midpoint(one.from.at(2), one.to.at(2))};
                    return std::abs(apart(middle, 0, 0) - from_monster) < 0.1 && std::abs(one.radius - part.radius) < 0.01;
                }), std::format("a part of monster {} is as far from its middle as in the area", kind));
            }
            if (kind != 77) {
                const auto of_part = [&](const int part) { return *std::ranges::find(body, part, &game::body_sphere::part); };
                constexpr int tail = 4;
                check(of_part(0).from.at(2) > 100 && of_part(tail).from.at(2) < -100, std::format("monster {} has its head in front and its tail behind", kind));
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

    void quests(const world& game) {
        check(game.quests.size() == 450, std::format("{} quests", game.quests.size()));
        std::map<int, int> hard;
        int empty = 0; // the ones that only gather
        for (const game::quest_content& one : game.quests) {
            empty += one.monsters.empty() ? 1 : 0;
            hard[one.rank] += one.hard ? 1 : 0;
        }
        check(empty == 38, std::format("{} quests have no monsters", empty));
        // the monsters of a quest are not all of the same strength
        const auto mixed = std::ranges::count_if(game.quests, [](const game::quest_content& one) { return std::ranges::any_of(one.monsters, [&](const game::placed_monster& other) { return other.row != one.monsters.front().row; }); });
        check(mixed == 27, std::format("{} quests with monsters of different strength", mixed));
        const auto of_rank = [&](const int rank) { return static_cast<int>(std::ranges::count_if(game.quests, [rank](const game::quest_content& one) { return one.rank == rank; })); };
        check(of_rank(1) == 154 && of_rank(2) == 135 && of_rank(3) == 86, std::format("{} quests of low rank, {} of high, {} of G", of_rank(1), of_rank(2), of_rank(3)));
        check(hard[1] == 0 && hard[2] == 58 && hard[3] == 86, std::format("{}, {} and {} hard ones", hard[1], hard[2], hard[3]));

        // a file of another quest, one cut in the middle and one that is no quest at all
        const game::loaded_module& eboot = game.eboot;
        check(!error_of([&] { (void)game::read_quest(eboot, 10101, game.quest_file); }).contains("Quest"), "the right quest reads");
        check(error_of([&] { (void)game::read_quest(eboot, 10102, game.quest_file); }).contains("10102"), "a file of another quest");
        check(error_of([&] { (void)game::read_quest(eboot, 10101, game.quest_file.substr(0, 200)); }).contains("10101"), "a quest cut off");
        check(error_of([&] { (void)game::read_quest(eboot, 10101, std::string(4096, 'x')); }).contains("10101"), "no quest");
        check(error_of([&] { (void)game::quest_subfile_of(eboot, 65000); }).contains("65000"), "a quest without a file");
    }

    void ranks(const world& game) {
        std::map<int, int> count;
        for (const game::monster& one : game.monsters) {
            check(!one.ranks.empty() && std::ranges::is_sorted(one.ranks, {}, &game::monster_rank::rank), std::format("monster {} has {} ranks", one.kind, one.ranks.size()));
            for (const game::monster_rank& rank : one.ranks) {
                count[rank.rank]++;
                check(rank.damage >= 0.6 && rank.damage <= 1.05 && rank.part_health >= 0.9 && rank.part_health < 5, std::format("monster {} in rank {}: damage {}, parts {}", one.kind, rank.rank, rank.damage, rank.part_health));
            }
        }
        check(count[1] == 39 && count[2] == 51 && count[3] == 47, std::format("{}, {} and {} monsters in the ranks", count[1], count[2], count[3]));
        const auto of = [&](const int kind) { return std::ranges::find(game.monsters, kind, &game::monster::kind)->ranks; };
        const std::vector<game::monster_rank> rathian = of(1);
        check(rathian.size() == 3 && std::abs(rathian.at(0).damage - 0.95) < 0.01 && std::abs(rathian.at(1).damage - 0.8) < 0.03 && std::abs(rathian.at(2).damage - 0.7) < 0.03, std::format("the damage to Rathian: {:.2f}, {:.2f}, {:.2f}", rathian.at(0).damage, rathian.at(1).damage, rathian.at(2).damage));
        check(std::abs(rathian.at(2).part_health - 3.29) < 0.1, std::format("the parts of Rathian take {} in G rank", rathian.at(2).part_health));
        // two of its six quests of high rank are hard ones
        check(!rathian.at(0).hard && !rathian.at(1).hard && rathian.at(2).hard, "only G rank makes Rathian fight harder");
        check(of(7).size() == 1 && of(7).front().rank == 1 && of(71).size() == 2, "the ranks of Lao-Shan Lung and White Fatalis");
    }

    void places(const world& game) {
        for (const int kind : game.kinds) {
            const std::vector<game::monster_place>& all = game.places.at(kind);
            std::set<std::pair<int, int>> different;
            for (const game::monster_place& one : all) {
                different.emplace(one.map, one.area);
            }
            check(!all.empty() && all.size() <= 4 && different.size() == all.size(), std::format("monster {} has {} places", kind, all.size()));
        }
        const game::monster_place& snow = game.places.at(51).front();
        check(snow.map == 11 && snow.area == 97, std::format("Blangonga lives on map {} in area {}", snow.map, snow.area));
        // the quests without a rank would put it on another map
        const game::monster_place& desert = game.places.at(8).at(1);
        check(desert.map == 3 && desert.area == 145, std::format("Cephadrome lives on map {} in area {} too", desert.map, desert.area));
        const game::monster_place& tower = game.places.at(71).front();
        check(tower.map == 15 && tower.area == 124, std::format("White Fatalis lives on map {} in area {}", tower.map, tower.area));
    }

    int frames_of(const std::vector<game::body_stance>& stances) {
        return std::accumulate(stances.begin(), stances.end(), 0, [](const int sum, const game::body_stance& one) { return sum + one.frames; });
    }

    double share_of(const std::vector<game::body_stance>& stances, const std::function<bool(const game::body_stance&)>& counts) {
        std::vector<game::body_stance> some;
        std::ranges::copy_if(stances, std::back_inserter(some), counts);
        return static_cast<double>(frames_of(some)) / frames_of(stances);
    }

    // a monster with nothing but its number
    // before the fights
    game::monster only(const world& game, const int kind) {
        const game::monster& all = *std::ranges::find(game.monsters, kind, &game::monster::kind);
        game::monster out = {kind, "", all.parts, {}, 0};
        out.ranks = all.ranks;
        out.rage = all.rage;
        for (const game::monster_status& one : all.statuses) {
            out.statuses.push_back({one.kind, one.threshold, one.drain_frames, one.drain, one.growth});
        }
        return out;
    }

    game::monster watched(const world& game, const int kind, const game::monster_source& source, const unsigned int threads, const std::function<void(int, int)>& progress = {}, const std::uint32_t seed = 1) {
        std::vector<game::monster> one = {only(game, kind)};
        game::read_motion({game.eboot, game.task, game.sub}, {source}, one, {progress, {}, threads, seed});
        return one.front();
    }

    void motion(const world& game) {
        const std::vector<game::monster>& all = game.monsters;

        std::map<int, game::monster> by_kind;
        std::size_t rows = 0;
        for (const game::monster& one : all) {
            by_kind.emplace(one.kind, one);
            rows += one.stances.size();
            check(frames_of(one.stances) == frames_of(all.front().stances), std::format("monster {} is watched for {} frames", one.kind, frames_of(one.stances)));
            check(std::ranges::all_of(one.stances, [](const game::body_stance& stance) { return stance.frames > 0; }), std::format("a stance of monster {} takes time", one.kind));
            for (const game::part_break& hit : one.breaks) {
                check(std::ranges::contains(one.body, hit.part, &game::body_sphere::counted), std::format("part {} of monster {} reacts and nothing can hit it", hit.part, one.kind));
                rows += hit.stances.size();
                // two reactions, each looked at every ten frames, Shogun Ceanataur leaves without its shell
                const int seen = (one.kind == 67 || one.kind == 87) && hit.part == 2 ? 1 : 2;
                check(std::abs(frames_of(hit.stances) - seen * hit.frames) <= 20, std::format("part {} of monster {}: stances for {} frames, {} reactions of {}", hit.part, one.kind, frames_of(hit.stances), seen, hit.frames));
                check(hit.health > 0 && hit.frames >= 10 && hit.frames <= 600 && !hit.stances.empty() && hit.part >= 0 && hit.part < 8, std::format("part {} of monster {}: health {}, {} frames, {} stances", hit.part, one.kind, hit.health, hit.frames, hit.stances.size()));
            }
        }
        std::cout << rows << " stances\n";
        check(rows < 40000, std::format("{} stances", rows));

        // four fights that are not the same
        check(std::ranges::any_of(by_kind.at(1).stances, [](const game::body_stance& stance) { return stance.frames % 240 != 0; }), "the fights of Rathian differ");
        // Vespoid Queen only fights in the third of its places, that must not make its fights the same
        const std::size_t of_queen = by_kind.at(80).stances.size();
        check(of_queen > 100, std::format("Vespoid Queen has {} stances", of_queen));
        // the ones of the desert dig themselves in, and nothing else is under the ground as a whole
        const auto under = [&](const int kind) {
            return share_of(by_kind.at(kind).stances, [](const game::body_stance& stance) { return std::ranges::all_of(stance.low, [](const int low) { return low == game::out_of_reach; }); });
        };
        for (const int kind : {14, 26, 43, 44}) {
            check(under(kind) > 0.03 && under(kind) < 0.3, std::format("monster {} is under the ground for {:.2f}", kind, under(kind)));
        }
        for (const int kind : {1, 2, 11, 75}) {
            check(under(kind) == 0, std::format("monster {} is under the ground for {:.2f}", kind, under(kind)));
        }

        // the quests of G rank make many fight in another way
        const auto high_up = [](const game::body_stance& stance) { return stance.low.at(0) > upright_swing; };
        const game::monster& rathalos = by_kind.at(11);
        check(share_of(rathalos.hard_stances, high_up) > share_of(rathalos.stances, high_up) + 0.1, std::format("the head of Rathalos is out of reach for {:.2f}, in G rank for {:.2f}", share_of(rathalos.stances, high_up), share_of(rathalos.hard_stances, high_up)));
        const auto changed = std::ranges::count_if(all, [](const game::monster& one) { return !one.hard_stances.empty(); });
        check(by_kind.at(7).hard_stances.empty() && changed > 25 && changed < 59, std::format("{} monsters fight in another way in G rank", changed));
        const auto attacks_of = [](const game::monster& one, const bool hard, const bool enraged) {
            std::vector<std::pair<bool, std::vector<game::attack_contact>>> out;
            for (const game::fight_contacts& fight : one.contacts) {
                if (fight.hard == hard && fight.enraged == enraged) {
                    out.emplace_back(fight.far, fight.contacts);
                }
            }
            return out;
        };
        for (const bool enraged : {false, true}) {
            check(std::ranges::none_of(all, [&](const game::monster& one) {
                return (enraged ? one.hard_angry_stances : one.hard_stances) == (enraged ? one.angry_stances : one.stances) && !one.hard_stances.empty() && attacks_of(one, true, enraged) == attacks_of(one, false, enraged);
            }), "a monster that fights the same way in G rank has it once");
        }
        // it stands in the same way and does not attack in the same way
        const game::monster& basarios = by_kind.at(22);
        check(attacks_of(basarios, true, false).size() == 2 && attacks_of(basarios, true, false) != attacks_of(basarios, false, false), "Basarios attacks in another way in G rank");
        check(std::ranges::all_of(all, [&](const game::monster& one) { return one.hard_stances.empty() || frames_of(one.hard_stances) == frames_of(one.stances); }), "both ways are watched for the same time");

        const auto near = [&](const int kind) { return share_of(by_kind.at(kind).stances, [](const game::body_stance& stance) { return stance.near; }); };
        check(near(21) < 0.6, std::format("the hunter is near Plesioth for {:.2f}", near(21)));
        check(near(6) > 0.85, std::format("the hunter is near Yian Kut-Ku for {:.2f}", near(6)));

        const auto break_of = [&](const int kind, const int part) -> const game::part_break& {
            for (const game::part_break& one : by_kind.at(kind).breaks) {
                if (one.part == part) {
                    return one;
                }
            }
            throw std::runtime_error(std::format("part {} of monster {} does not react", part, kind));
        };
        const int fall = break_of(1, 3).frames;
        const int flinch = break_of(2, 2).frames;
        check(fall >= 200 && fall <= 235, std::format("Rathian falls for {} frames", fall));
        check(flinch >= 120 && flinch <= 150, std::format("Fatalis flinches for {} frames", flinch));
        const auto low_head = [](const game::body_stance& stance) { return stance.low.at(0) < upright_swing; };
        const double usual = share_of(by_kind.at(2).stances, low_head);
        const double hurt = share_of(break_of(2, 2).stances, low_head);
        check(hurt > usual, std::format("the head of Fatalis is in reach for {:.2f} usually and {:.2f} when it flinches", usual, hurt));
        // also the ones that dig, fly or walk on in a siege
        for (const auto& [kind, one] : by_kind) {
            for (const int part : one.body | std::views::transform(&game::body_sphere::counted) | std::ranges::to<std::set>()) {
                const bool reacts = std::ranges::contains(one.breaks, part, &game::part_break::part);
                check(reacts == (game::part_health(game.task, kind, part) > 0), std::format("part {} of monster {} {}", part, kind, reacts ? "reacts without health" : "never reacts"));
            }
        }

        std::vector<std::pair<int, int>> reports;
        const game::monster alone = watched(game, 1, game.grounded.at(1), 1, [&reports](const int done, const int whole) { reports.emplace_back(done, whole); });
        check(std::ranges::is_sorted(reports) && reports.size() > 30 && reports.back().first == reports.back().second, std::format("{} reports", reports.size()));
        const game::monster& many = by_kind.at(1);
        check(alone.stances == many.stances && alone.hard_stances == many.hard_stances && alone.angry_stances == many.angry_stances && alone.hard_angry_stances == many.hard_angry_stances, "one thread finds the same stances as many");
        check(alone.breaks == many.breaks, "one thread finds the same reactions as many");
        check(alone.statuses == many.statuses, "one thread finds the same statuses as many");
        check(alone.contacts == many.contacts, "one thread finds the same attacks as many");
    }

    const game::monster& monster_of(const world& game, const int kind) {
        return *std::ranges::find(game.monsters, kind, &game::monster::kind);
    }

    void statuses(const world& game) {
        for (const game::monster& one : game.monsters) {
            for (const game::monster_status& status : one.statuses) {
                const std::string what = std::format("status {} of monster {}", static_cast<int>(status.kind), one.kind);
                check(status.length >= 140 && status.length < 6000, std::format("{} lasts {} frames", what, status.length));
                check(std::abs(frames_of(status.stances) - 2 * status.length) <= 120, std::format("{}: stances for {} frames, twice {}", what, frames_of(status.stances), status.length));
                check(std::ranges::any_of(status.stances, [](const game::body_stance& stance) { return std::ranges::any_of(stance.low, [](const int low) { return low < upright_swing; }); }), what + " leaves something in reach");
                check(status.raised >= 0 && status.raised <= 1 && (status.kind == game::status::paralysis || status.raised == 0), std::format("{} raises the damage for {:.2f} of it", what, status.raised));
            }
        }
        const auto of = [&](const int kind, const game::status status) { return *std::ranges::find(monster_of(game, kind).statuses, status, &game::monster_status::kind); };
        const auto lasts = [&](const int kind, const game::status status, const int frames) {
            check(std::abs(of(kind, status).length - frames) <= 5, std::format("status {} of monster {} lasts {} frames, not {}", static_cast<int>(status), kind, of(kind, status).length, frames));
        };
        lasts(1, game::status::paralysis, 299);
        lasts(1, game::status::stun, 411);
        lasts(1, game::status::sleep, 1015);
        lasts(14, game::status::paralysis, 449);
        lasts(43, game::status::sleep, 1615);
        lasts(52, game::status::paralysis, 299);
        lasts(75, game::status::sleep, 5509);
        lasts(80, game::status::sleep, 1199);
        // it digs again and again in the first fight with this seed
        const game::monster& digging = watched(game, 43, game.grounded.at(43), 0, {}, 20001);
        check(std::ranges::all_of(digging.statuses, [](const game::monster_status& status) { return status.length > 0; }), "another fight stops Black Diablos when the first one does not");
        check(of(1, game::status::paralysis).raised == 1 && of(14, game::status::paralysis).raised == 0, "a paralysed Rathian is hurt more, Diablos not");
        check(of(79, game::status::paralysis).raised > 0.6 && of(79, game::status::paralysis).raised < 0.95, std::format("King Shakalaka is hurt more for {:.2f} of it", of(79, game::status::paralysis).raised));
    }

    void rage(const world& game) {
        const auto near = [](const std::vector<game::body_stance>& stances) { return share_of(stances, [](const game::body_stance& stance) { return stance.near; }); };
        const auto of = [](const game::monster& one) { return one.hard_angry_stances.empty() ? one.angry_stances : one.hard_angry_stances; };
        const auto calm = [](const game::monster& one) { return one.hard_stances.empty() ? one.stances : one.hard_stances; };
        int angry = 0;
        for (const game::monster& one : game.monsters) {
            angry += one.angry_stances.empty() ? 0 : 1;
            check(one.angry_stances.empty() || frames_of(one.angry_stances) == frames_of(one.stances), std::format("monster {} is watched in rage for {} frames", one.kind, frames_of(one.angry_stances)));
        }
        check(monster_of(game, 2).angry_stances.empty(), "Fatalis dies before it gets angry");
        check(angry >= 55, std::format("{} monsters get angry", angry));
        const game::monster& rathalos = monster_of(game, 11);
        check(near(of(rathalos)) < near(calm(rathalos)) - 0.05, std::format("Rathalos is near for {:.2f}, in rage for {:.2f}", near(calm(rathalos)), near(of(rathalos))));
        const game::monster& plesioth = monster_of(game, 21);
        check(near(of(plesioth)) > near(calm(plesioth)) + 0.05, std::format("Plesioth is near for {:.2f}, in rage for {:.2f}", near(calm(plesioth)), near(of(plesioth))));

        // it ends by itself and goes on while the monster lies
        game::monster_fight fight = game.fight(1);
        while (!fight.can_be_broken()) {
            fight.step();
        }
        fight.enrage();
        for (int waited = 0; !fight.is_angry() && waited < 300; waited++) {
            fight.step();
        }
        int length = 0;
        while (fight.is_angry() && length < 5000) {
            if (length == 600) {
                fight.give_status(game::status::sleep);
            }
            fight.step();
            length++;
        }
        check(std::abs(length - 1800) <= 2, std::format("Rathian is angry for {} frames, asleep for some of them", length));
        check(fight.is_in_status(game::status::sleep) || length > 1615, "the sleep began");
    }

    void grounds(const world& game) {
        check(game.grounded.size() == game.monsters.size() - 4, std::format("{} monsters fight on the ground of the game", game.grounded.size()));
        const auto near = [](const game::body_stance& stance) { return stance.near; };
        // Plesioth in the water, a hunter that never goes there
        const game::monster_source& of_plesioth = game.grounded.at(21);
        int swims = 0;
        int seen = 0;
        for (const game::monster_place& place : of_plesioth.places) {
            for (std::uint32_t seed = 1; seed <= 2; seed++) {
                game::monster_fight fight({game.eboot, game.task, game.sub}, of_plesioth.files, {21, place, seed, false, &of_plesioth.grounds.at(place.area)});
                for (int look = 0; look < 100 && fight.is_here(); look++) {
                    const game::monster_pose pose = fight.look_after(60);
                    seen++;
                    swims += pose.state == 4 ? 1 : 0;
                    check(std::ranges::all_of(pose.parts, [](const auto& part) { return !part || (part->low > -5000 && part->high < 20000); }), "the heights of Plesioth are above the hunter");
                }
            }
        }
        const double share = static_cast<double>(swims) / seen;
        check(share > 0.2 && share < 0.4, std::format("Plesioth swims for {:.2f}", share));

        tests::in_parallel(2, [&](const std::size_t number) {
            const int kind = number == 0 ? 49 : 15;
            const game::monster flat = watched(game, kind, {game.files.at(kind), game.places.at(kind)}, 0);
            const game::monster& real = monster_of(game, kind);
            const auto out = [](const game::body_stance& stance) { return !stance.near || stance.low.at(0) > upright_swing; };
            if (kind == 49) {
                check(share_of(real.stances, near) > share_of(flat.stances, near) + 0.05, std::format("walls keep Azure Rathalos near for {:.2f}, on flat ground it is for {:.2f}", share_of(real.stances, near), share_of(flat.stances, near)));
            }
            else {
                check(share_of(real.stances, out) > share_of(flat.stances, out) + 0.1, std::format("the head of Khezu is out of reach for {:.2f}, on flat ground for {:.2f}", share_of(real.stances, out), share_of(flat.stances, out)));
            }
        });
        // Diablos digs itself out on a floor above the one it begins on, Red Khezu jumps down from a ledge
        tests::in_parallel(2, [&](const std::size_t number) {
            const auto [kind, area] = std::array{std::pair{14, 219}, std::pair{45, 232}}.at(number);
            const game::monster_source& source = game.grounded.at(kind);
            const auto place = std::ranges::find(source.places, area, &game::monster_place::area);
            if (place == source.places.end()) {
                check(false, std::format("monster {} is not in area {}", kind, area));
                return;
            }
            game::monster_fight fight({game.eboot, game.task, game.sub}, source.files, {kind, *place, 1, false, &source.grounds.at(area)});
            int together = 0;
            for (int look = 0; look < 100; look++) {
                together += fight.look_after(60).near ? 1 : 0;
            }
            check(together > 60, std::format("the hunter goes round to monster {} in area {}, near for {} of 100", kind, area, together));
        });
        check(error_of([] { (void)game::read_ground([](const std::size_t) { return std::string(64, '\0'); }, 7); }).contains("area 7"), "a file without ground");
    }

    // Basarios goes to another area in the first piece already, the look that finds it there is none of the fight
    void leaving(const world& game) {
        constexpr int basarios = 22;
        constexpr int longest_wait = 3000;
        const game::monster_source& source = game.grounded.at(basarios);
        std::set<std::pair<bool, std::array<int, 7>>> here; // every frame of the fights, the import looks at some of them
        int left = 0;
        // every piece goes on in another fight when the monster leaves, with the seeds of the import
        for (std::uint32_t number = 0; number < 4; number++) {
            std::unique_ptr<game::monster_fight> fight;
            std::uint32_t tried = 0;
            int waited = 0;
            for (int seen = 0; seen < 2 * 40 * 60; ) {
                if (!fight || !fight->is_here() || waited > longest_wait) {
                    left += fight && !fight->is_here() ? 1 : 0;
                    const game::monster_place& place = source.places.at((number + tried) % source.places.size());
                    fight = std::make_unique<game::monster_fight>(game::code_modules{game.eboot, game.task, game.sub}, source.files, game::fight_setup{basarios, place, 1 + number + 7 * tried, false, &source.grounds.at(place.area)});
                    check(fight->is_here(), "a fight begins where the monster is");
                    tried++;
                    waited = 0;
                }
                fight->step_in_full();
                if (!fight->is_here() || !fight->is_fighting() || fight->is_angry()) {
                    waited++;
                    continue;
                }
                waited = 0;
                seen++;
                if (!fight->is_settled()) {
                    continue;
                }
                const game::monster_pose pose = fight->pose();
                std::array<int, 7> low{};
                for (std::size_t part = 0; part < low.size(); part++) {
                    const auto& there = pose.parts.at(part);
                    low.at(part) = there && there->high > 0 ? static_cast<int>(std::lround(there->low)) : game::out_of_reach;
                }
                here.emplace(pose.near, low);
            }
        }
        check(left > 0, "Basarios leaves");
        const auto watched_there = std::ranges::find(game.monsters, basarios, &game::monster::kind);
        for (const game::body_stance& stance : watched_there->stances) {
            check(here.contains({stance.near, stance.low}), "a stance of Basarios is of the fight");
        }
    }

    void stopped_motion(const world& game) {
        std::vector<game::monster> all;
        std::vector<game::monster_source> sources;
        for (const int kind : game.kinds) {
            all.push_back(only(game, kind));
            sources.push_back({game.files.at(kind), game.places.at(kind)});
        }
        std::stop_source stop;
        std::chrono::steady_clock::time_point asked;
        const std::jthread asker([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            asked = std::chrono::steady_clock::now();
            stop.request_stop();
        });
        bool stopped = false;
        try {
            game::read_motion({game.eboot, game.task, game.sub}, sources, all, {{}, stop.get_token()});
        }
        catch (const game::reading_stopped&) {
            stopped = true;
        }
        const double late = std::chrono::duration<double>(std::chrono::steady_clock::now() - asked).count();
        // the other tests keep every core busy meanwhile, all of the reading takes far longer
        check(stopped && late < 2, std::format("the reading stops {:.2f} s after it is asked to", late));
        check(std::ranges::all_of(all, [](const game::monster& one) { return one.stances.empty(); }), "nothing of it stays");

        // the caller has enough of it when the first fight is over
        asked = {};
        bool refused = false;
        try {
            game::read_motion({game.eboot, game.task, game.sub}, sources, all, {[&](int, int) {
                asked = std::chrono::steady_clock::now();
                throw std::logic_error("enough");
            }, {}});
        }
        catch (const std::logic_error&) {
            refused = true;
        }
        const double after = std::chrono::duration<double>(std::chrono::steady_clock::now() - asked).count();
        check(refused && after < 5, std::format("the others stop {:.2f} s after it", after));

        // what goes wrong in a thread comes out
        game::monster_files broken = game.files.at(1);
        broken.overlay.reset();
        std::vector<game::monster> one = {only(game, 1)};
        bool thrown = false;
        try {
            game::read_motion({game.eboot, game.task, game.sub}, {{broken, game.places.at(1)}}, one, {});
        }
        catch (const game::reading_stopped&) {
        }
        catch (const std::runtime_error&) {
            thrown = true;
        }
        check(thrown, "an error of a thread reaches the caller");
    }

    void wrong_modules(const world& game) {
        game::monster_files none = game.files.at(1);
        none.overlay.reset();
        bool thrown = false;
        try {
            game::monster_fight fight({game.eboot, game.task, game.sub}, none, {1, game.places.at(1).front(), 1});
            for (int frame = 0; frame < 100; frame++) {
                fight.step();
            }
        }
        catch (const std::runtime_error&) {
            thrown = true;
        }
        check(thrown, "a monster without its code is an error");
    }

    void contacts(const world& game) {
        const auto of = [&](const int kind, const bool hard, const bool enraged, const bool far) -> const std::vector<game::attack_contact>* {
            const std::vector<game::fight_contacts>& all = monster_of(game, kind).contacts;
            const auto found = std::ranges::find_if(all, [&](const game::fight_contacts& one) { return one.hard == hard && one.enraged == enraged && one.far == far; });
            return found == all.end() ? nullptr : &found->contacts;
        };
        const auto in_a_minute = [](const std::vector<game::attack_contact>& all, const int part) {
            return std::ranges::fold_left(all, 0.0, [part](const double sum, const game::attack_contact& one) { return sum + (one.part == part ? one.count / 5 : 0); });
        };
        for (const game::monster& one : game.monsters) {
            const std::string name = std::format("monster {}", one.kind);
            for (const bool hard : {false, true}) {
                for (const bool enraged : {false, true}) {
                    const std::vector<game::body_stance>& stances = hard ? enraged ? one.hard_angry_stances : one.hard_stances : enraged ? one.angry_stances : one.stances;
                    for (const bool far : {false, true}) {
                        check((of(one.kind, hard, enraged, far) != nullptr) == !stances.empty(), std::format("{} is counted as it is watched, hard {} enraged {} far {}", name, hard, enraged, far));
                    }
                }
            }
            for (const game::fight_contacts& fight : one.contacts) {
                for (const game::attack_contact& contact : fight.contacts) {
                    const bool known = (contact.kind >= 1 && contact.kind <= 7) || contact.kind == 0x12 || contact.kind == 0x13 || contact.kind == 0x14 || (contact.kind >= 0x16 && contact.kind <= 0x1E);
                    check(known, std::format("{} does something of kind {:x}", name, contact.kind));
                    check(contact.part >= 0 && contact.part < 7 && contact.frames > 0 && contact.count > 0 && (!contact.away || (*contact.away >= 50 && *contact.away <= 600)), std::format("{}: part {}, {} frames, {} times", name, contact.part, contact.frames, contact.count));
                }
                // a hunter cannot be hit more than twice a second
                for (int part = 0; part < 7; part++) {
                    check(in_a_minute(fight.contacts, part) < 120, std::format("{} reaches part {} {:.1f} times a minute", name, part, in_a_minute(fight.contacts, part)));
                }
            }
        }
        for (int part = 0; part < 7; part++) {
            const double near = in_a_minute(*of(1, false, false, false), part);
            check(near >= 1 && near <= 17, std::format("Rathian reaches a hunter beside part {} {:.1f} times a minute", part, near));
            // it breathes fire at one
            const double far = in_a_minute(*of(1, false, false, true), part);
            check(far >= 4 && far <= 20 && far == in_a_minute(*of(1, false, false, true), 0), std::format("Rathian reaches a far hunter that aims at part {} {:.1f} times a minute", part, far));
        }
        check(std::ranges::all_of(monster_of(game, 58).contacts, [](const game::fight_contacts& one) { return one.contacts.empty(); }), "Yama Tsukami reaches nobody");
        check(std::ranges::any_of(*of(14, false, false, false), [](const game::attack_contact& one) { return one.kind >= 0x1A; }), "Diablos roars loudly");
        // the same roar throws the hunter over, which is worse
        check(std::ranges::any_of(*of(75, false, false, false), [](const game::attack_contact& one) { return one.kind == 2 && one.push == 50; }), "the roar of Tigrex hits the hunter");
    }

    // the same touch as in the game, on a grid around every monster
    void touches_of_the_game(const world& game) {
        each(game.kinds, [&](const int kind) {
            for (const double distance : {200.0, 1500.0}) {
                game::monster_fight fight = game.fight(kind, 3, distance);
                game::attack_judge judge(fight);
                int touched = 0;
                int missed = 0;
                int wrong = 0;
                for (int frame = 0; frame < 4000; frame++) {
                    fight.step_in_full();
                    const auto [x, z] = judge.monster_place();
                    for (const std::uint32_t address : judge.attacks()) {
                        const game::monster_attack attack = judge.attack_at(address);
                        for (int column = -5; column <= 5; column++) {
                            for (int row = -5; row <= 5; row++) {
                                const bool ours = game::touches(attack, x + 90 * column, z + 90 * row, 0);
                                const bool theirs = judge.hits(address, x + 90 * column, z + 90 * row);
                                wrong += ours == theirs ? 0 : 1;
                                (theirs ? touched : missed)++;
                            }
                        }
                    }
                }
                check(wrong == 0, std::format("monster {} at {}: {} of {} touches are not the ones of the game", kind, distance, wrong, touched + missed));
                check((kind != 1 && kind != 75) || (touched > 1000 && missed > 1000), std::format("monster {} at {}: {} touches and {} misses", kind, distance, touched, missed));
            }
        });
    }

    void attacks(const world& game) {
        each(game.kinds, [&](const int kind) {
            for (const double distance : {200.0, 900.0}) {
                game::monster_fight fight = game.fight(kind, 1, distance);
                game::monster_fight same = game.fight(kind, 1, distance);
                bool equal = true;
                for (int frame = 0; frame < five_minutes; frame++) {
                    fight.step();
                    same.step();
                    equal &= fight.get_action() == same.get_action() && fight.has_attacks() == same.has_attacks();
                }
                check(equal, std::format("monster {} at {} attacks the same twice", kind, distance));
            }
        });

        const auto shots = [&](const double distance) {
            int out = 0;
            for (std::uint32_t seed = 1; seed <= 3; seed++) {
                game::monster_fight fight = game.fight(1, seed, distance);
                const game::attack_judge judge(fight);
                for (int frame = 0; frame < five_minutes; frame++) {
                    fight.step();
                    out += static_cast<int>(std::ranges::count_if(judge.attacks(), [&](const std::uint32_t address) { return judge.is_shot(address); }));
                }
            }
            return out;
        };
        const int near = shots(200);
        const int far = shots(1500);
        check(near == 0, std::format("Rathian breathes fire at a hunter beside it in {} frames", near));
        check(far > 100, std::format("Rathian breathes fire at a hunter far away in {} frames", far));

        game::monster_fight rathian = game.fight(1);
        std::set<int> pushes;
        bool all_known = true;
        bool agree = true;
        for (int frame = 0; frame < five_minutes; frame++) {
            rathian.step_in_full();
            const std::vector<game::monster_attack> now = rathian.attacks();
            agree &= rathian.has_attacks() || now.empty();
            for (const game::monster_attack& one : now) {
                all_known &= !one.shapes.empty() && one.kind > 0 && one.kind <= 0x1E;
                if (one.kind == 2) {
                    pushes.insert(one.push);
                }
            }
        }
        check(all_known, "every attack of Rathian has a shape and a kind");
        check(agree, "there are attacks when it has them");
        check(pushes == std::set{30, 40}, std::format("Rathian pushes in {} ways", pushes.size()));

        game::monster_fight unsettled = game.fight(1);
        const game::attack_judge of_unsettled(unsettled);
        for (int frame = 0; frame < five_minutes && of_unsettled.attacks().empty(); frame++) {
            unsettled.step();
        }
        check(error_of([&] { (void)unsettled.attacks(); }).contains("settled"), "an attack of a skeleton that did not move has no place");
    }

    void broken_animation(const world&) {
        // one bone with a track, the sizes in the third number of both
        const auto numbers = [](const std::vector<std::uint32_t>& all) {
            std::string out;
            for (const std::uint32_t one : all) {
                for (int byte = 0; byte < 4; byte++) {
                    out += static_cast<char>(one >> (8 * byte) & 0xFF);
                }
            }
            return out;
        };
        const auto read = [&](const std::uint32_t bone, const std::uint32_t track) { return error_of([&] { (void)game::read_animation(numbers({0, 1, 0, 0, 0, 0, 1, bone, 1, 0, track}), 0); }); };
        check(read(24, 12).empty(), "a whole animation: " + read(24, 12));
        check(read(0, 12).contains("animation") && read(24, 0).contains("animation"), "a bone or a track without a size would never end");
    }
}

// the name of a test runs only that one
int main(const int arguments, const char* const* const values) {
    const char* const path = std::getenv("SETSMITH_ISO");
    if (path == nullptr || !std::filesystem::is_regular_file(path)) {
        std::cout << "SKIPPED, SETSMITH_ISO names no file\n";
        return skipped;
    }
    const char* const imported = std::getenv("SETSMITH_DB");
    if (imported == nullptr || !std::filesystem::is_regular_file(imported)) {
        std::cout << "SKIPPED, SETSMITH_DB names no file\n";
        return skipped;
    }
    const world game = open(path, imported);
    const std::vector<std::pair<std::string, std::function<void(const world&)>>> tests = {{"everything moves", everything_moves}, {"heights", heights}, {"bodies", bodies}, {"broken parts", broken_parts}, {"quests", quests}, {"ranks", ranks}, {"places", places}, {"motion", motion}, {"statuses", statuses}, {"rage", rage}, {"grounds", grounds}, {"leaving", leaving}, {"stopped motion", stopped_motion}, {"touches of the game", touches_of_the_game}, {"attacks", attacks}, {"contacts", contacts}, {"wrong modules", wrong_modules}, {"broken animation", broken_animation}};
    tests::in_parallel(tests.size(), [&](const std::size_t number) {
        const auto& [name, test] = tests.at(number);
        if (arguments > 1 && name != values[1]) {
            return;
        }
        try {
            test(game);
        }
        catch (const std::exception& error) {
            check(false, name + " threw " + error.what());
        }
    });
    std::cout << checks - failures << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
