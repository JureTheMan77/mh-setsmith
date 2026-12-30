//
// what the import reads for the damage against a monster: made up modules first, then the game data in SETSMITH_DB
//

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <functional>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "common/sqlite_database.h"
#include "common/sqlite_statement.h"
#include "game/animation_reader.h"
#include "game/loaded_module.h"
#include "game/monster_reader.h"
#include "game/move_reader.h"

namespace {
    int checks = 0;
    int failures = 0;

    void check(const bool ok, const std::string& what) {
        checks++;
        if (!ok) {
            failures++;
            std::cout << "FAIL " << what << "\n";
        }
    }

    bool throws(const std::function<void()>& work) {
        try {
            work();
        }
        catch (const std::runtime_error&) {
            return true;
        }
        return false;
    }

    // every row as its columns joined by spaces
    std::vector<std::string> rows(const common::sqlite_database& database, const std::string& sql, const int columns) {
        std::vector<std::string> out;
        common::sqlite_statement query = database.prepare(sql);
        while (query.step()) {
            std::string row;
            for (int column = 0; column < columns; column++) {
                row += (column > 0 ? " " : "") + query.column_text(column);
            }
            out.push_back(row);
        }
        return out;
    }

    int number(const common::sqlite_database& database, const std::string& sql) {
        common::sqlite_statement query = database.prepare(sql);
        return query.step() ? query.column_int(0) : -1;
    }

    void overlay_reads_by_address() {
        std::string module(64, '\0');
        module.replace(0, 4, "MWo3");
        module.replace(8, 4, std::string("\x80\xA5\xA5\x09", 4));
        module.replace(32, 13, "game_task.ovl");
        module.at(50) = 7;
        const game::loaded_module one = game::loaded_module::overlay(module, "game_task.ovl", 0x09A5A580);
        check(one.u8(0x09A5A580 + 50) == 7, "an overlay reads a byte by its address");
        check(throws([&] { (void) one.u8(0x09A5A57F); }), "an address before the overlay is refused");
        check(throws([&] { (void) one.u32(0x09A5A580 + 62); }), "a value past the overlay is refused");
        check(throws([&] { (void) game::loaded_module::overlay(module, "lobby_task.ovl", 0x09A5A580); }), "another overlay is refused");
    }

    constexpr std::uint32_t code = 0x09A5A580 + 64;

    // a play of animation 1401 from unit 10 with the blend 4, a hit of record 1 and lui 36.0
    std::string module_with_a_move() {
        std::string module(0x1A0000, '\0');
        module.replace(0, 4, "MWo3");
        module.replace(8, 4, std::string("\x80\xA5\xA5\x09", 4));
        module.replace(32, 13, "game_task.ovl");
        const std::vector<std::uint32_t> words = {
            0x24050579, // li a1, 1401
            0x24060004, // li a2, 4
            0x0C000000 | (0x088D85BC & 0x0FFFFFFF) >> 2, // jal
            0x2407000A, // li a3, 10
            0x24060001, // li a2, 1
            0x0C000000 | (0x09B5E0F0 & 0x0FFFFFFF) >> 2, // jal
            0x00000000,
            0x3C024210, // lui v0, 36.0
        };
        const auto put = [&](const std::size_t at, const std::uint32_t word) {
            for (int byte = 0; byte < 4; byte++) {
                module.at(at + static_cast<std::size_t>(byte)) = static_cast<char>(word >> 8 * byte & 0xFF);
            }
        };
        for (std::size_t index = 0; index < words.size(); index++) {
            put(code - 0x09A5A580 + 4 * index, words.at(index));
        }
        const std::size_t record = 0x09BF7168 - 0x09A5A580 + 24;
        module.at(record) = 20;
        module.at(record + 2) = 46;
        module.at(record + 16) = 5;
        module.at(record + 17) = 28;
        return module;
    }

    std::vector<game::move> read_one(const std::uint32_t play, const std::uint32_t hit, const std::uint32_t window) {
        const game::loaded_module task = game::loaded_module::overlay(module_with_a_move(), "game_task.ovl", 0x09A5A580);
        const game::loaded_module eboot = game::loaded_module::eboot(std::string(64, '\0'));
        const game::move_source source = {.weapon_class = 0, .name = "swing", .label = "Swing", .pieces = {{.call = play}}, .hits = {{.record = hit}}, .next = {{.name = "swing", .from = window}}};
        return game::read_moves({eboot, task, eboot}, {{0, {{1401, {100, 0}}}}}, {}, {source});
    }

    void moves_come_out_of_the_code() {
        const std::vector<game::move> moves = read_one(code + 8, code + 20, code + 28);
        check(moves.size() == 1 && moves.front().length == 96, "a move is its blend, the rest of the animation and the step that sees its end");
        const game::move& swing = moves.front();
        check(swing.hits.size() == 1 && swing.hits.front().at == 14 && swing.hits.front().power == 46 && swing.hits.front().freeze == 5 && swing.hits.front().spirit == 28, "the hit with its unit");
        check(swing.next.size() == 1 && swing.next.front().at == 32 && swing.next.front().name == "swing", "the window with its unit");
        const std::vector<std::vector<std::uint32_t>> shifted = {{code + 12, code + 20, code + 28}, {code + 8, code + 24, code + 28}, {code + 8, code + 20, code + 32}};
        for (std::size_t index = 0; index < shifted.size(); index++) {
            const std::vector<std::uint32_t>& places = shifted.at(index);
            std::string message;
            try {
                (void) read_one(places.at(0), places.at(1), places.at(2));
            }
            catch (const std::runtime_error& error) {
                message = error.what();
            }
            check(message.contains("swing") && message.contains(std::format("{:#x}", places.at(index))), "a shifted address is refused by name and address: " + message);
        }
    }

    void moves_of_the_game(const common::sqlite_database& database) {
        const auto length = [&](const int weapon_class, const int animation) {
            return number(database, std::format("select LENGTH from ANIMATION where CLASS = {} and NUMBER = {}", weapon_class, animation));
        };
        check(length(-1, 413) == 362 && length(-1, 28) == 58 && length(8, 1403) == 216 && length(5, 1404) == 154, "lengths of animations");

        struct edge {
            int weapon_class;
            std::string from;
            std::string to;
            std::string expected; // AT, CHARGE
        };
        // the window of the code with the blend of the move before it and the steps the game takes in between
        std::vector<edge> edges = {
            {0, "side", "up_after_side", "78 0"}, {0, "side_after_charge", "dodge", "88 0"}, {0, "charge", "slash_3", "38 80"}, {0, "charge_after_side", "slash_3_after_side", "6 80"},
            {0, "charge_after_up", "slash_2", "52 60"}, {0, "idle", "sheathe", "4 0"}, {0, "sheathe", "draw", "64 0"}, {0, "draw", "slash_3_drawn", "46 80"}, {0, "slash_3", "side_after_charge", "52 0"}, {2, "charge", "release_2", "42 60"}, {2, "third_swing", "golf_swing", "66 0"},
            {2, "dodge", "charge", "44 0"}, {3, "thrust", "second_thrust", "42 0"}, {3, "hop", "thrust", "34 0"}, {4, "dodge", "rising_after_dodge", "48 0"}, {6, "spin", "dodge", "68 0"},
            {7, "bounce", "slash_after_bounce", "24 0"}, {8, "bounce", "right_after_bounce", "34 0"}, {9, "thrust", "shot", "42 0"}, {9, "hop", "quick_reload", "34 0"}, {9, "guard", "wyvern_fire", "21 0"},
            {0, "side", "idle", "198 0"}, {0, "idle", "side", "4 0"}, {5, "shot_weak", "idle", "52 0"}, {5, "shot_medium", "idle", "112 0"}, {1, "shot_strong", "idle", "144 0"},
            {5, "rapid_next", "idle", "20 0"}, {5, "rapid_next_slow", "idle", "34 0"}, {1, "reload", "idle", "156 0"}, {10, "draw", "shot", "34 0"}, {10, "shot", "draw", "40 0"},
            {10, "shot_uncharged", "draw", "22 0"}, {10, "coat", "idle", "176 0"},
            // a whetstone: the weapon is put away first, only Sword and Shield keeps it drawn
            {0, "sheathe", "sharpen", "64 0"}, {2, "sheathe", "sharpen", "78 0"}, {3, "sheathe", "sharpen", "96 0"}, {6, "sheathe", "sharpen", "56 0"}, {7, "sheathe", "sharpen", "70 0"},
            {8, "sheathe", "sharpen", "82 0"}, {9, "sheathe", "sharpen", "96 0"}, {4, "idle", "sharpen", "4 0"}, {0, "sharpen", "draw", "370 0"}, {4, "sharpen", "draw", "370 0"},
            {2, "draw", "charge_after_release", "58 0"}, {2, "draw", "dodge", "66 0"}, {3, "draw", "second_thrust", "58 0"}, {4, "draw", "rising", "40 0"}, {6, "draw", "reverse", "50 0"},
            {7, "draw", "second_slash", "70 0"}, {8, "draw", "leave_1", "134 0"}, {8, "draw", "dodge", "122 0"}, {9, "draw", "second_thrust", "80 0"}, {9, "draw", "shot", "80 0"}};
        // measured in the game step by step, from the first step of a move to that of the next one: a finished animation takes one step more and most moves
        // begin a step after the press, those of the Hunting Horn and the end of a charge at once
        const std::vector<edge> measured = {
            {0, "side", "up_after_side", "78 0"}, {0, "up_after_side", "side_after_up", "88 0"}, {0, "side_after_up", "dodge", "72 0"}, {0, "side", "idle", "198 0"}, {0, "idle", "side", "4 0"},
            {0, "charge", "slash_0", "62 0"}, {0, "charge", "slash_3", "38 80"}, {2, "charge", "release_1", "42 30"}, {2, "charge", "release_2", "42 60"},
            {8, "right", "left", "84 0"}, {8, "left", "right", "84 0"}, {8, "left", "idle", "110 0"}, {8, "idle", "pound", "2 0"},
            {5, "shot_weak", "idle", "52 0"}, {5, "idle", "shot_weak", "4 0"}, {5, "idle", "reload", "2 0"}, {1, "shot_weak", "idle", "52 0"}, {1, "idle", "shot_weak", "4 0"}, {1, "idle", "reload", "2 0"},
            {5, "rapid_first", "idle", "26 0"}, {5, "rapid_next", "idle", "20 0"}, {5, "rapid_last_0", "idle", "46 0"}, {10, "draw", "shot_uncharged", "34 0"}, {10, "shot", "draw", "40 0"}, {10, "shot", "idle", "48 0"},
            {8, "recital", "leave_1", "122 0"}, {8, "right", "quick_recital", "64 0"}, {8, "left", "quick_recital", "66 0"}, {8, "quick_recital", "leave_3", "64 0"}, {8, "leave_1", "idle", "90 0"},
            {6, "spin", "dodge", "68 0"}, {7, "stab_after_slash", "dodge", "94 0"}, {8, "right", "dodge", "76 0"}, {9, "next_shot", "slam", "42 0"}, {9, "shot", "next_shot", "32 0"}};
        edges.append_range(measured);
        for (const edge& one : edges) {
            const std::vector<std::string> found = rows(database, std::format("select n.AT, n.CHARGE from MOVE_NEXT n join MOVE f on f.ID = n.MOVE_ID join MOVE t on t.ID = n.NEXT_ID where f.CLASS = {} and f.NAME = '{}' and t.NAME = '{}'",
                                                                       one.weapon_class, one.from, one.to), 2);
            check(found == std::vector{one.expected}, std::format("class {}: {} to {} at {}, found {}", one.weapon_class, one.from, one.to, one.expected, found.empty() ? "nothing" : found.front()));
        }

        struct hits {
            int weapon_class;
            std::string name;
            std::vector<std::string> expected; // AT, POWER, FREEZE, SPIRIT, FACTOR
        };
        const std::vector<hits> all = {
            {0, "side_after_charge", {"66 36 5 0 100"}}, {0, "slash_3", {"38 110 5 0 130"}}, {0, "slash_3_drawn", {"38 110 5 0 130"}}, {2, "release_2", {"22 20 3 0 100", "76 76 3 0 100"}}, {6, "spin", {"20 15 2 0 100", "28 10 2 0 100", "38 6 2 0 100", "68 15 2 0 100", "72 10 1 0 100", "82 6 1 0 100"}},
            {7, "slash", {"50 33 1 28 100"}}, {8, "pound", {"26 15 3 0 100", "86 48 3 0 100"}},
            {2, "draw", {"32 20 3 0 100"}}, {3, "draw", {"38 28 2 0 100"}}, {4, "draw", {"32 16 2 0 100"}}, {6, "draw", {"34 7 1 0 100", "34 7 1 0 100", "42 7 1 0 100", "42 7 1 0 100"}},
            {7, "draw", {"44 33 1 28 100"}}, {8, "draw", {"36 38 3 0 100"}}, {9, "draw", {"42 34 2 0 100"}}};
        for (const hits& one : all) {
            check(rows(database, std::format("select h.AT, h.POWER, h.FREEZE, h.SPIRIT, h.FACTOR from MOVE_HIT h join MOVE m on m.ID = h.MOVE_ID where m.CLASS = {} and m.NAME = '{}' order by h.POSITION", one.weapon_class, one.name), 5) == one.expected,
                  std::format("class {}: the hits of {}", one.weapon_class, one.name));
        }
        // the records 41 and 42 have no good moment
        check(rows(database, "select m.CLASS, m.NAME, h.POSITION from MOVE_HIT h join MOVE m on m.ID = h.MOVE_ID where h.WELL_TIMED = 0 and h.KIND = 'blade' order by h.MOVE_ID, h.POSITION", 3)
                  == std::vector<std::string>{"6 third 1", "6 third 2"}, "the hits that are never well timed");
        check(number(database, "select count(*) from MOVE_HIT h join MOVE m on m.ID = h.MOVE_ID where m.CLASS = 6 and m.NAME = 'demon_dance'") == 11, "the demon dance hits eleven times");
        check(rows(database, "select KIND, AT from MOVE_HIT h join MOVE m on m.ID = h.MOVE_ID where m.CLASS = 9 and m.NAME in ('shot', 'reload', 'wyvern_fire') order by m.NAME, h.POSITION", 2)
                  == std::vector<std::string>{"reload 46", "shell 2", "wyvern 152"}, "shells, the reload and Wyvern's Fire");
        check(number(database, "select count(distinct CLASS) from MOVE") == 11, "every class has moves");
        check(number(database, "select count(*) from MOVE m where CLASS not in (1, 5, 10) and NAME not in ('idle', 'bounce', 'demon_mode', 'recital') and not exists (select 1 from MOVE_NEXT n where n.NEXT_ID = m.ID)") == 0, "every move can be reached");
        check(number(database, "select count(*) from MOVE m where not exists (select 1 from MOVE_NEXT n where n.MOVE_ID = m.ID)") == 0, "every move goes on");
        check(number(database, "select count(*) from MOVE_NEXT n join MOVE m on m.ID = n.MOVE_ID where n.AT < 0 or n.AT > m.LENGTH") == 0, "every window is inside its move");
        check(number(database, "select count(*) from MOVE_HIT h join MOVE m on m.ID = h.MOVE_ID where h.AT < 0 or h.AT > m.LENGTH") == 0, "every hit is inside its move");
        check(rows(database, "select f.NAME, t.NAME, n.SPIRIT_FROM, n.SPIRIT_TO from MOVE_NEXT n join MOVE f on f.ID = n.MOVE_ID join MOVE t on t.ID = n.NEXT_ID where f.NAME = 'idle' and t.NAME like 'spirit%' order by t.NAME", 4)
                  == std::vector<std::string>{"idle spirit_slash 15 100", "idle spirit_slash_empty 0 14"}, "the gauge a spirit slash needs");
        // a recital by hand from the table at 0x09C06DD8 and the lengths of the animations
        check(rows(database, "select m.NAME, m.LENGTH, h.AT, h.POWER from MOVE m join MOVE_HIT h on h.MOVE_ID = m.ID where m.CLASS = 8 and (m.NAME = 'recital' or m.NAME like 'swing_%' or m.NAME like 'leave_%') order by m.NAME", 4)
                  == std::vector<std::string>{"leave_1 90 34 26", "leave_2 94 38 26", "leave_3 90 34 26", "recital 122 44 26", "swing_1_to_2 170 42 43", "swing_1_to_3 138 30 41", "swing_2_to_1 134 36 38",
                                              "swing_2_to_3 140 34 41", "swing_3_to_1 132 34 38", "swing_3_to_2 170 42 43"}, "the recital");
        check(rows(database, "select VALUE from CODE_VALUE where NAME in ('sharpen.effect', 'sharpen.skip_from', 'sharpen.skip_to') order by NAME", 1) == std::vector<std::string>{"260.0", "98.0", "238.0"}, "the sharpening");
    }

    void shots_of_the_game(const common::sqlite_database& database) {
        const auto one_row = [&](const std::string& sql, const int columns) {
            const std::vector<std::string> found = rows(database, sql, columns);
            return found.size() == 1 ? found.front() : std::format("{} rows", found.size());
        };
        check(rows(database, "select CLASS, CUT, IMPACT from CLASS_FACTOR order by CLASS", 3)
                  == std::vector<std::string>{"0 100 0", "2 0 100", "3 100 72", "4 112 0", "6 100 0", "7 100 0", "8 0 100", "9 97 0"}, "the factors of the blade classes");
        check(number(database, "select count(*) from SHELL") == 15 && one_row("select POWER, FIRE from SHELL where ROW_ID = 0", 2) == "12 4" && one_row("select POWER, FIRE from SHELL where ROW_ID = 13", 2) == "48 12", "the shells");
        check(rows(database, "select POWER, FIRE from WYVERN_FIRE order by ROW_ID", 2) == std::vector<std::string>{"30 10", "36 12", "42 14", "45 15", "48 16"}, "Wyvern's Fire");
        check(number(database, "select count(*) from WEAPON_SHELLS") == number(database, "select count(*) from WEAPON where CLASS = 9"), "every Gunlance has shells");

        const std::string ammo = "select POWER, ifnull(KIND, '-'), VALUE, BY_ATTACK, MOST_HITS, ifnull(CARRIED, '-'), RECOIL, RELOAD, BLAST_POWER, BLAST_FIRE, BLASTS from AMMO where NAME = '{}'";
        const std::map<std::string, std::string> expected = {
            {"Normal S Lv1", "6 - 0 0 1 - 8 5 0 0 0"}, {"Normal S Lv2", "12 - 0 0 1 99 9 6 0 0 0"}, {"Normal S Lv3", "10 - 0 0 4 99 9 7 0 0 0"},
            {"Pierce S Lv3", "8 - 0 0 5 60 10 8 0 0 0"}, {"Pellet S Lv1", "5 water 5 0 3 60 10 5 0 0 0"}, {"Crag S Lv2", "3 - 0 0 1 9 12 8 30 45 1"}, {"Clust S Lv1", "6 - 0 0 1 3 13 8 32 2 3"},
            {"Clust S Lv3", "6 - 0 0 1 3 14 10 32 2 5"}, {"Flaming S", "7 fire 45 1 1 60 9 6 0 0 0"}, {"Dragon S", "1 dragon 64 0 5 3 13 9 0 0 0"}, {"Poison S Lv2", "15 poison 50 0 1 8 14 9 0 0 0"}};
        for (const auto& [name, row] : expected) {
            const std::string found = one_row(std::vformat(ammo, std::make_format_args(name)), 11);
            check(found == row, std::format("{}: {}, found {}", name, row, found));
        }
        check(rows(database, "select NAME from AMMO where RANGE_2 is not null order by ID", 1)
                  == std::vector<std::string>{"Normal S Lv1", "Normal S Lv2", "Normal S Lv3", "Pierce S Lv1", "Pierce S Lv2", "Pierce S Lv3", "Crag S Lv1", "Crag S Lv2", "Crag S Lv3"}, "the ammo with a critical distance");
        const std::string flight = "FLIGHT || ' ' || SPEED || ' ' || SLOWED || ' ' || RANGE_1 || ifnull(' ' || RANGE_2 || ' ' || RANGE_3 || ' ' || RANGE_4 || ' ' || RANGE_5, '')";
        const std::map<std::string, std::string> flights = {
            {"Normal S Lv1", "ends 190.0 0.7 0 9 12 15 25"}, {"Normal S Lv3", "bounces 190.0 0.7 0 13 17 21 25"}, {"Pierce S Lv1", "goes_through 150.0 0.7 7 13 21 25 32"}, {"Pierce S Lv3", "goes_through 150.0 0.7 7 17 25 29 32"},
            {"Pellet S Lv1", "bursts 80.0 0.7 20"}, {"Pellet S Lv3", "bursts 100.0 0.7 22"}, {"Crag S Lv2", "ends 155.0 0.7 4 8 12 19 31"}, {"Clust S Lv1", "ends 100.0 0.7 48"}, {"Flaming S", "ends 190.0 0.7 12"},
            {"Freeze S", "goes_through 150.0 0.7 16"}, {"Dragon S", "goes_through 80.0 0.4 60"}, {"Poison S Lv1", "ends 150.0 0.7 32"}};
        for (const auto& [name, way] : flights) {
            const std::vector<std::string> found = rows(database, "select " + flight + " from AMMO where NAME = '" + name + "'", 1);
            check(found == std::vector{way}, std::format("{} flies {}, found {}", name, way, found.empty() ? "nothing" : found.front()));
        }
        check(rows(database, "select SPEED_SPREAD, count(*) from AMMO group by SPEED_SPREAD order by SPEED_SPREAD", 2) == std::vector<std::string>{"-16.0 6", "-10.0 14", "-5.0 4", "-3.0 2"}, "what chance does to the speed of the ammo");
        check(rows(database, "select distinct SPEED_SPREAD from ARROW order by SPEED_SPREAD", 1) == std::vector<std::string>{"-10.0", "-8.0", "-5.0"}, "and of the arrows");
        check(rows(database, "select distinct round(SHOT_SPREAD, 2) from WEAPON_BOWGUNS order by 1", 1) == std::vector<std::string>{"1.0", "1.05", "1.1"}, "and the bowguns do to that");
        // on the way: down after some frames, up by chance, and now and then to the side
        const std::string drift = "round(FALL, 2) || ' ' || round(FALL_SPREAD, 2) || ' ' || FALL_AFTER || ' ' || round(LIFT, 4) || ' ' || SWAY";
        check(rows(database, "select NAME, " + drift + " from AMMO where NAME in ('Normal S Lv1', 'Pierce S Lv1', 'Dragon S') order by ID", 2)
                  == std::vector<std::string>{"Normal S Lv1 0.5 0.25 12 0.0035 5.0", "Pierce S Lv1 0.5 0.25 12 0.0035 2.0", "Dragon S 0.3 0.15 24 0.002 1.0"}, "how the ammo leaves its way");
        check(rows(database, "select round(FALL, 2) || ' ' || FALL_SPREAD || ' ' || FALL_AFTER || ' ' || round(LIFT, 4) || ' ' || SWAY from ARROW where SHOT_KIND in (0, 5, 12) and ANGLE = 0 order by SHOT_KIND", 1)
                  == std::vector<std::string>{"2.0 -0.25 3 0.005 5.0", "1.35 -0.25 3 0.0035 2.0", "0.8 -0.25 1 0.001 1.0"}, "how the arrows do");
        check(rows(database, "select distinct round(SHOT_SPEED, 2), round(SHOT_FALL, 2), round(SHOT_SWAY, 2) from WEAPON_BOWGUNS order by 1", 3) == std::vector<std::string>{"0.8 1.5 2.8", "0.85 1.2 3.0", "0.9 1.3 2.5", "0.95 1.2 2.6"}, "what the bowguns do to it");
        check(rows(database, "select FLIGHT, count(*) from AMMO group by FLIGHT order by FLIGHT", 2) == std::vector<std::string>{"bounces 1", "bursts 3", "ends 15", "goes_through 7"}, "how the ammo flies");
        check(rows(database, "select distinct BLAST_RADIUS from AMMO where BLASTS = 1", 1) == std::vector<std::string>{"100.0"}, "the explosion of Crag S");
        check(rows(database, "select distinct BLAST_RADIUS from AMMO where BLASTS > 1", 1) == std::vector<std::string>{"200.0"}, "the bombs of Clust S");
        check(rows(database, "select distinct round(SHOT_SPEED, 2), round(SHOT_REACH, 2) from WEAPON_BOWGUNS order by 1", 2) == std::vector<std::string>{"0.8 1.25", "0.85 1.18", "0.9 1.11", "0.95 1.05"}, "how fast the bowguns shoot");
        check(rows(database, "select " + flight + " from ARROW where SHOT_KIND in (0, 5, 12) and ANGLE = 0 order by SHOT_KIND", 1)
                  == std::vector<std::string>{"ends 130.0 0.7 6 11 13 25 30", "ends 100.0 0.7 5 9 12 20 25", "goes_through 120.0 0.7 8 16 22 26 28"}, "how Rapid, Scatter and Pierce fly");
        check(rows(database, "select SHOT_KIND, group_concat(ANGLE, ' ') from (select SHOT_KIND, round(ANGLE) as ANGLE from ARROW order by SHOT_KIND, ANGLE) where SHOT_KIND between 5 and 9 group by SHOT_KIND", 2)
                  == std::vector<std::string>{"5 -8.0 0.0 8.0", "6 -13.0 0.0 13.0", "7 -16.0 -8.0 0.0 8.0 16.0", "8 -20.0 -10.0 0.0 10.0 20.0", "9 -20.0 -10.0 0.0 10.0 20.0"}, "the arrows of Scatter spread");
        check(number(database, "select count(*) from ARROW where ANGLE != 0 and SHOT_KIND not between 5 and 9") == 0, "the others do not");
        check(number(database, "select count(*) from WEAPON_AMMO a join AMMO b on b.ID = a.AMMO_ID where b.NAME = 'Normal S Lv2' and a.FROM_SKILL = 0") == 236, "every bowgun loads Normal S Lv2");
        check(number(database, "select count(*) from WEAPON_AMMO where AMMO_ID < 15") == 236 * 15 && number(database, "select count(*) from WEAPON_AMMO where AMMO_ID >= 15 and FROM_SKILL = 1") == 0,
              "a skill can add each of the first fifteen");
        check(number(database, "select count(*) from WEAPON_AMMO where CLIP < 1") == 0, "every loadable ammo has a clip");
        check(number(database, "select count(distinct WEAPON_ID) from WEAPON_RAPID") == 80, "Light Bowguns with rapid fire, two more have it for Recov S only");
        check(number(database, "select count(*) from WEAPON_RAPID r join WEAPON w on w.ID = r.WEAPON_ID where w.CLASS != 5") == 0, "only Light Bowguns have it");
        check(number(database, "select count(*) from WEAPON_RAPID r join WEAPON w on w.ID = r.WEAPON_ID where w.NAME = 'Absolute Bow'") == 5, "the rapid fire of Absolute Bow");
        check(rows(database, "select AMMO_ID, SHOTS, round(FACTOR, 2), PACE from WEAPON_RAPID r join WEAPON w on w.ID = r.WEAPON_ID where w.NAME = 'Absolute Bow' and AMMO_ID < 16 order by 1", 4) == std::vector<std::string>{"3 5 0.5 1", "15 3 0.6 0"}, "its Pierce S Lv1 and Flaming S");
        check(rows(database, "select PACE, count(*) from WEAPON_RAPID group by PACE order by PACE", 2) == std::vector<std::string>{"0 73", "1 12", "2 9", "3 4"}, "how many rapid fires have which pace");
        check(number(database, "select count(*) from WEAPON_RAPID r where not exists (select 1 from WEAPON_AMMO a where a.WEAPON_ID = r.WEAPON_ID and a.AMMO_ID = r.AMMO_ID and a.FROM_SKILL = 0)") == 0, "rapid fire only with ammo the gun loads");
        check(rows(database, "select KIND, count(*), sum(IMPROVED) from WEAPON_COATING group by KIND order by KIND", 3)
                  == std::vector<std::string>{"close_range 60 0", "paint 117 0", "paralysis 72 5", "poison 78 7", "power 105 0", "sleep 72 4"}, "the coatings of the bows");
        check(rows(database, "select VALUE from ARROW_POISON order by SHOT_KIND", 1) == std::vector<std::string>{"13", "7", "5", "4", "4", "5", "6", "4", "4", "4", "5", "4", "4", "4", "4"}, "poison by the kind of a shot");
        check(rows(database, "select SHOT_KIND, group_concat(POWER, '+'), max(MOST_HITS) from (select * from ARROW order by SHOT_KIND, POSITION) group by SHOT_KIND", 3)
                  == std::vector<std::string>{"0 12 1", "1 4+12 1", "2 3+4+12 1", "3 2+3+4+12 1", "4 3+3+4+12 1", "5 4+4+5 1", "6 5+5+6 1", "7 4+4+5+5+5 1", "8 4+4+5+5+6 1", "9 5+5+5+5+6 1", "10 6 3", "11 6 4", "12 6 5",
                                              "13 6 5", "14 6 5"}, "the arrows");

        // what weapon_damage.cpp carried before the import read it
        const std::map<std::string, double> values = {
            {"sharpness.attack.0", 0.5}, {"sharpness.attack.1", 0.75}, {"sharpness.attack.2", 1.0}, {"sharpness.attack.3", 1.125}, {"sharpness.attack.4", 1.25}, {"sharpness.attack.5", 1.3}, {"sharpness.attack.6", 1.5},
            {"sharpness.element.0", 0.25}, {"sharpness.element.1", 0.5}, {"sharpness.element.2", 0.75}, {"sharpness.element.3", 1.0}, {"sharpness.element.4", 1.0625}, {"sharpness.element.5", 1.125}, {"sharpness.element.6", 1.2},
            {"bow.attack.0", 0.4}, {"bow.attack.1", 1.0}, {"bow.attack.2", 1.5}, {"bow.attack.3", 1.7}, {"bow.element.0", 0.7}, {"bow.element.1", 0.85}, {"bow.element.2", 1.0}, {"bow.element.3", 1.125},
            {"bowgun.damage", 1.15}, {"shot.distance.0", 1.0}, {"shot.distance.1", 1.5}, {"shot.distance.3", 0.8}, {"shot.distance.4", 0.5}, {"shot.radius", 30}, {"bomb.speed", 8}, {"bomb.speed_spread", -6}, {"bomb.up", 2}, {"bomb.fall", 0.9}, {"bomb.fall_spread", 0.25}, {"bomb.waits", 30}, {"bomb.radius", 30}, {"gunlance.thrust.radius", 40}, {"gunlance.thrust.from", 40}, {"gunlance.thrust.to", 220}, {"shell.near.0.radius", 120}, {"shell.near.1.to", 180}, {"shell.near.2.from", 150}, {"shell.near.2.to", 400}, {"shell.far.0.radius", 45}, {"shell.far.1.radius", 200}, {"shell.far.2.from", 300}, {"wyvern_fire.radius", 140}, {"wyvern_fire.from", 0}, {"wyvern_fire.to", 500}, {"wyvern_fire.again", 19}, {"bowgun.barrel_speed", 0.05}, {"low_health.attack", 1.3}, {"shot.bounce", 0.6}, {"shot.quiet", 4}, {"pellet.every", 3}, {"pellet.radius.0", 300}, {"pellet.radius.4", 700}, {"bow.arrow_speed.0", -21}, {"bow.arrow_speed.2", -6}, {"bow.arrow_speed.3", 0}, {"bow.arrow_spread.0", 1}, {"bow.arrow_spread.1", 0.9}, {"bow.arrow_spread.3", 0.5}, {"bow.arrow_fall.0", 0.05}, {"bow.arrow_fall.3", 0}, {"bow.arrow_fall_spread.0", 1}, {"bow.arrow_fall_spread.2", 0.7}, {"bow.arrow_lift.0", 0}, {"bow.arrow_lift.3", 0.0015}, {"bow.arrow_sway.1", 0.9}, {"bow.arrow_sway.3", 0.5},
            {"bowgun.barrel_fall", -0.2}, {"bowgun.barrel_sway", -2}, {"precision.fall_up", 2}, {"precision.fall_down", 0.5}, {"precision.sway_up", 3}, {"precision.sway_down", 0.3}, {"precision.arrow_fall_up", 2}, {"precision.arrow_fall_down", 0.5}, {"precision.arrow_sway_up", 4}, {"precision.arrow_sway_down", 0.2},
            {"shot.sway_until", 20}, {"shot.sway_below", 0x2000}, {"shot.chance.lift", 0x147F}, {"shot.chance.sway", 0x3045}, {"shot.chance.side", 0x3121}, {"critical.better", 1.25}, {"critical.worse", 0.75}, {"dual_blades.element", 0.7}, {"dual_blades.dance_element", 0.7},
            {"hit.bounce", 0.25}, {"hit.good", 0.45}, {"power_coating.power", 1.5}, {"shot.skill.0", 1.1}, {"shot.skill.1", 1.3}, {"shot.skill.2", 1.1}, {"shot.element_up", 1.2}, {"shot.status_up", 1.125}, {"shell.low_sharpness", 0.75}, {"artillery.shell", 1.1}, {"artillery_god.shell", 1.2}, {"artillery.crag", 1.5}, {"artillery_god.crag", 2.0},
            {"sharpness.badly_timed.0", 0.5}, {"sharpness.badly_timed.1", 0.5}, {"sharpness.badly_timed.2", 0.5}, {"sharpness.badly_timed.3", 1}, {"sharpness.badly_timed.4", 1}, {"sharpness.badly_timed.5", 1}, {"sharpness.badly_timed.6", 1},
            {"sharpness.hit", -1}, {"sharpness.bounce", -2}, {"shell.loaded.0", 5}, {"shell.loaded.1", 2}, {"shell.loaded.2", 3}, {"shell.sharpness.0", -3}, {"shell.sharpness.1", -7}, {"shell.sharpness.2", -4},
            {"wyvern_fire.sharpness", -20}, {"spirit.gain_weak", 0.75}, {"spirit.gain", 1.0}, {"spirit.gain_good", 1.1}, {"bow.poison.0", 0.5}, {"bow.poison.3", 1.5}, {"poison_coating.improved", 1.5}, {"bow.paralysis.0", 0.5}, {"bow.paralysis.1", 1}, {"bow.paralysis.2", 1.3}, {"bow.paralysis.3", 1.3}, {"bow.sleep.0", 0.5}, {"bow.sleep.1", 1}, {"bow.sleep.2", 1.3}, {"bow.sleep.3", 1.3},
            {"paralysis_coating.improved", 1.5}, {"sleep_coating.improved", 1.5}, {"paralysis_coating.carried", 20}, {"sleep_coating.carried", 20}, {"close_range_coating.carried", 20},
            {"status.growths", 4}, {"status.growths_hard", 6}, {"status.raised", 1.1}, {"status.asleep", 3}, {"status.sleep_wait", 30},
            {"song.first_note", 40}, {"song.next_note", 60}, {"song.length.0", 5400}, {"song.more.0", 2700}, {"song.length_expert.0", 7200}, {"song.more_expert.0", 3600}, {"song.length.1", 3600}, {"song.more.1", 2700},
            {"song.length_expert.1", 4500}, {"song.more_expert.1", 3600}, {"song.length.2", 2700}, {"song.more.2", 1800}, {"song.length_expert.2", 3600}, {"song.more_expert.2", 2700}, {"song.length.30", 2700}, {"song.more.30", 1800},
            {"song.length_expert.30", 3600}, {"song.more_expert.30", 2700}, {"song.power.1", 1.15}, {"song.power.2", 1.2}, {"song.power.30", 1.2},
            {"spirit.attack", 10}, {"stamina.full", 300}, {"stamina.back", 2}, {"stamina.dodge", -75}, {"stamina.demon_mode", -1}, {"stamina.draw", -1}, {"whetstone.carried", 20}, {"power_coating.carried", 50}, {"poison_coating.carried", 20}, {"stamina.constitution_1", 1.2}, {"stamina.constitution_2", 1.35}, {"stamina.runner_mask", 1}, {"stamina.flat_footed_every", 5},
            {"bowgun.weak_recoil", 9}, {"bowgun.medium_recoil", 11}, {"bowgun.recoil_silencer", -1}, {"bowgun.recoil_1", -2}, {"bowgun.recoil_2", -4}, {"bowgun.recoil_auto_reload", -1},
            {"bowgun.fast_reload", 5}, {"bowgun.medium_reload", 8}, {"bowgun.reload_skill.49", -3}, {"bowgun.reload_skill.52", 3}, {"bow.coat_speed.47", 1.17647}, {"bow.coat_speed.52", 0.76923},
            {"bowgun.reload_speed_fast", 1.25}, {"bowgun.reload_speed_slow", 0.75},
            // an attack of the monster: a unit is half a frame, an animation ends a frame after its last unit
            {"dodge.safe", 6}, {"dodge.safe_1", 4}, {"dodge.safe_2", 6}, {"dodge.frames", 31}, {"hop.frames", 22},
            {"guard.light.0", 15}, {"guard.hard.0", 40}, {"guard.light.1", 15}, {"guard.hard.1", 15}, {"guard.light.3", 40}, {"guard.hard.3", 50}, {"guard.light.4", 21}, {"guard.hard.4", 21}, {"guard.light.9", 40}, {"guard.hard.9", 50},
            {"guard.less_1", -10}, {"guard.less_2", -20}, {"guard.more_1", 10}, {"guard.more_2", 20}, {"guard.wear.0", -1}, {"guard.wear.1", -2}, {"guard.wear.2", -10},
            {"guard.frames.0.0", 11}, {"guard.frames.0.1", 18}, {"guard.frames.0.2", 53}, {"guard.frames.1.0", 34}, {"guard.frames.1.2", 67}, {"guard.frames.3.0", 11}, {"guard.frames.3.1", 21}, {"guard.frames.3.2", 45},
            {"guard.frames.4.0", 21}, {"guard.frames.4.2", 68}, {"guard.frames.9.0", 11}, {"guard.frames.9.1", 21}, {"guard.frames.9.2", 45},
            // measured in the game to a frame, but the quakes and the weak blows of the other classes
            {"hurt.light_push", 11}, {"hurt.1.light.0", 11}, {"hurt.1.light.1", 13}, {"hurt.1.light.7", 13}, {"hurt.1.light.10", 13}, {"hurt.1", 46}, {"hurt.2", 127}, {"hurt.3", 161}, {"hurt.5", 72}, {"hurt.6", 47}, {"hurt.7", 85},
            {"hurt.19", 80}, {"hurt.20", 40}, {"hurt.22", 108}, {"hurt.23", 130}, {"hurt.24", 152}, {"hurt.25", 174},
            // a Mega Potion, its frames and the hands of the Light Bowgun and the bow are measured too
            {"potion.health", 50}, {"potion.speed_quick", 3.4}, {"potion.frames", 106}, {"potion.hands.1", 124}, {"potion.hands.5", 56}, {"potion.hands.10", 82}};
        for (const auto& [name, value] : values) {
            const std::vector<std::string> found = rows(database, std::format("select round(VALUE, 5) = {} from CODE_VALUE where NAME = '{}'", value, name), 1);
            check(found == std::vector<std::string>{"1"}, std::format("{} is {}", name, value));
        }
    }

    void monsters_have_unique_names() {
        // 90 names, then the ones where the subspecies have their own, without the four kinds the game never shows
        std::vector<std::string> texts(103);
        for (int kind = 0; kind < 90; kind++) {
            texts.push_back(std::format("Kind {}", kind));
        }
        for (int kind = 0; kind < 90; kind++) {
            if (kind != 18 && kind != 29 && kind != 32 && kind != 72) {
                texts.push_back(kind == 37 ? "Pink Kind 37" : std::format("Kind {}", kind));
            }
        }
        const std::vector<std::string> names = game::monster_names(texts);
        check(names.size() == 90 && names.at(37) == "Pink Kind 37" && names.at(72) == "Kind 72" && names.at(89) == "Kind 89", "the names of the subspecies");
        texts.at(193 + 80) = "Something Else";
        check(throws([&] { (void) game::monster_names(texts); }), "names that do not line up are refused");
    }

    void fights_of_the_game(const common::sqlite_database& database) {
        check(number(database, "select count(*) from MONSTER m where not exists (select 1 from MONSTER_STANCE s where s.MONSTER_ID = m.ID and s.HARD = 0 and s.PHASE = 0)") == 0, "every monster was seen in a usual fight");
        const int hard = number(database, "select count(distinct MONSTER_ID) from MONSTER_STANCE where HARD = 1 and PHASE = 0");
        check(hard == 34, std::format("{} monsters fight in another way in the hard quests", hard));
        check(number(database, "select count(*) from MONSTER_STANCE where HARD = 1 and PHASE > 1") == 0, "a monster that lies does the same in every quest");
        check(number(database, "select count(*) from MONSTER_BREAK b where not exists (select 1 from MONSTER_STANCE s where s.MONSTER_ID = b.MONSTER_ID and s.BROKEN = b.PART)") == 0, "every reaction was seen");
        check(number(database, "select count(*) from MONSTER_STANCE s where s.BROKEN <> -1 and not exists (select 1 from MONSTER_BREAK b where b.MONSTER_ID = s.MONSTER_ID and b.PART = s.BROKEN)") == 0, "no reaction of a part that has none");
        const std::string reactions = "select b.MONSTER_ID, b.PART, b.FRAMES as ALL_OF_IT, sum(s.FRAMES) as SEEN from MONSTER_BREAK b join MONSTER_STANCE s on s.MONSTER_ID = b.MONSTER_ID and s.BROKEN = b.PART group by b.MONSTER_ID, b.PART";
        // the two leave after their shell broke, so that one is seen once
        check(rows(database, "select m.NAME, r.PART from (" + reactions + ") r join MONSTER m on m.ID = r.MONSTER_ID where abs(SEEN - 2 * ALL_OF_IT) > 20 order by 1", 2) == std::vector<std::string>{"Shogun Ceanataur 2", "Terra S.Ceanataur 2"},
              "every other reaction was seen twice, every ten frames");
        check(number(database, "select count(*) from (" + reactions + ") where ALL_OF_IT < 1 or abs(SEEN - ALL_OF_IT) < abs(SEEN - 2 * ALL_OF_IT) and abs(SEEN - ALL_OF_IT) > 20") == 0, "and these once");
        check(number(database, "select count(*) from MONSTER_STANCE where (PHASE = 2) <> (BROKEN <> -1)") == 0, "only the reactions are of a part");
        check(number(database, "select count(*) from MONSTER_STANCE where FRAMES < 1") == 0, "every stance lasts");
        const std::string phase = "case STATUS when 'paralysis' then 3 when 'stun' then 4 else 5 end";
        check(number(database, "select count(*) from MONSTER_STATUS a where not exists (select 1 from MONSTER_STANCE s where s.MONSTER_ID = a.MONSTER_ID and s.PHASE = " + phase + ")") == 0, "every status was seen");
        check(number(database, "select count(*) from MONSTER_STANCE s where PHASE > 2 and not exists (select 1 from MONSTER_STATUS a where s.MONSTER_ID = a.MONSTER_ID and s.PHASE = " + phase + ")") == 0, "no status of a monster that has none");
        check(rows(database, "select STATUS, LENGTH, RAISED from MONSTER_STATUS a join MONSTER m on m.ID = a.MONSTER_ID where m.NAME = 'Rathian' order by STATUS", 3) == std::vector<std::string>{"paralysis 299 1.0", "sleep 1015 0.0", "stun 411 0.0"}, "how long Rathian lies");
        const std::string low = "coalesce(LOW_0, LOW_1, LOW_2, LOW_3, LOW_4, LOW_5, LOW_6)";
        check(number(database, "select count(*) from MONSTER m where not exists (select 1 from MONSTER_STANCE s where s.MONSTER_ID = m.ID and NEAR = 1 and " + low + " is not null)") == 0, "every monster can be hit at times");
        check(number(database, "select count(*) from MONSTER_STANCE where max(ifnull(LOW_0, 0), ifnull(LOW_1, 0), ifnull(LOW_2, 0), ifnull(LOW_3, 0), ifnull(LOW_4, 0), ifnull(LOW_5, 0), ifnull(LOW_6, 0)) = 9999") == 0,
              "a part out of reach has no height");
        // one that flies, one that digs, one whose leap leaves the picture
        check(number(database, "select count(*) from MONSTER_STANCE s join MONSTER m on m.ID = s.MONSTER_ID where m.NAME = 'Rathalos' and s.LOW_0 > 400") > 0, "Rathalos flies");
        check(number(database, "select count(*) from MONSTER_STANCE s join MONSTER m on m.ID = s.MONSTER_ID where m.NAME = 'Diablos' and " + low + " is null") > 0, "Diablos digs");
        check(number(database, "select count(*) from MONSTER_STANCE s join MONSTER m on m.ID = s.MONSTER_ID where m.NAME = 'Congalala' and s.LOW_0 > 10000 and s.NEAR = 0 and s.HARD = 1") > 0, "Congalala leaps");
        const int stances = number(database, "select count(*) from MONSTER_STANCE");
        check(stances > 5000 && stances < 40000, std::format("{} stances", stances));

        const int attacks = number(database, "select count(*) from MONSTER_ATTACK");
        check(attacks > 20000 && attacks < 60000, std::format("{} attacks", attacks));
        check(number(database, "select count(*) from MONSTER_ATTACK a where not exists (select 1 from MONSTER_STANCE s where s.MONSTER_ID = a.MONSTER_ID and s.HARD = a.HARD and s.PHASE = a.ENRAGED)") == 0, "an attack belongs to a fight that was seen");
        check(number(database, "select count(distinct a.MONSTER_ID) from MONSTER_ATTACK a where HARD = 1 and not exists (select 1 from MONSTER_ATTACK b where b.MONSTER_ID = a.MONSTER_ID and b.HARD = 0)") == 0, "a monster that attacks in the hard quests does so in the usual ones");
        check(number(database, "select count(distinct s.MONSTER_ID) from MONSTER_STANCE s where s.HARD = 1 and exists (select 1 from MONSTER_ATTACK b where b.MONSTER_ID = s.MONSTER_ID) and not exists (select 1 from MONSTER_ATTACK b where b.MONSTER_ID = s.MONSTER_ID and b.HARD = 1)") == 0, "and the other way round");
        check(number(database, "select count(*) from MONSTER_ATTACK where COUNT <= 0 or FRAMES < 1 or KIND < 1 or KIND > 30 or AWAY not between 50 and 600") == 0, "every attack can happen");
        check(number(database, "select count(*) from MONSTER_ATTACK a join MONSTER m on m.ID = a.MONSTER_ID where m.NAME = 'Yama Tsukami'") == 0, "Yama Tsukami does not attack");
        const auto of_rathian = [&](const std::string& where) { return number(database, "select round(sum(COUNT)) from MONSTER_ATTACK a join MONSTER m on m.ID = a.MONSTER_ID where m.NAME = 'Rathian' and HARD = 0 and ENRAGED = 0 and " + where); };
        check(of_rathian("PART = 0 and FAR = 0") >= 5 && of_rathian("PART = 0 and FAR = 0") <= 85, std::format("Rathian attacks a hunter at its head {} times in five minutes", of_rathian("PART = 0 and FAR = 0")));
        // the monsters aim at the hunter, also at one that shoots
        check(rows(database, "select m.NAME, f.FAR from MONSTER m, (select 0 as FAR union select 1) f where m.NAME <> 'Yama Tsukami' and (select total(a.COUNT) from MONSTER_ATTACK a where a.MONSTER_ID = m.ID and a.FAR = f.FAR and a.PART = 0) < 5", 2).empty(), "every monster reaches a hunter in front of it and one far away");
        check(number(database, "select count(*) from MONSTER_ATTACK where MIGHT < 0 or MIGHT > 255") == 0, "the might of an attack is a byte");
        check(rows(database, "select distinct m.NAME, a.PUSH from MONSTER_ATTACK a join MONSTER m on m.ID = a.MONSTER_ID where a.KIND between 2 and 4 and a.MIGHT = 0", 2) == std::vector<std::string>{"Rajang 35"}, "only one blow that throws the hunter over takes no health");
        // some touch the hunter with the body while they roar
        check(number(database, "select count(*) from MONSTER_ATTACK where KIND between 22 and 30 and (MIGHT > 10 or (MIGHT > 0 and PUSH < 30))") == 0, "a roar alone takes no health");

        check(number(database, "select count(*) from MONSTER m where not exists (select 1 from MONSTER_RANK r where r.MONSTER_ID = m.ID)") == 0, "every monster is hunted in a rank");
        check(number(database, "select count(*) from MONSTER_RANK where DAMAGE < 0.6 or DAMAGE > 1 or PART_HEALTH < 1") == 0, "a rank only makes a monster stronger");
        const auto ranks = [&](const std::string& name) { return rows(database, "select RANK, round(DAMAGE, 2), round(PART_HEALTH, 2), HARD from MONSTER_RANK r join MONSTER m on m.ID = r.MONSTER_ID where m.NAME = '" + name + "' order by RANK", 4); };
        const std::vector<std::string> rathian = ranks("Rathian");
        check(rathian == std::vector<std::string>{"1 0.95 1.05 0", "2 0.8 1.62 0", "3 0.7 3.29 1"}, "the ranks of Rathian: " + (rathian.size() == 3 ? rathian.at(0) + ", " + rathian.at(1) + ", " + rathian.at(2) : ""));
        check(number(database, "select count(*) from MONSTER_RANK where ATTACK < 0.9 or ATTACK > 5") == 0, "how much stronger a rank makes the attacks");
        check(rows(database, "select a.MONSTER_ID, a.RANK from MONSTER_RANK a join MONSTER_RANK b on b.MONSTER_ID = a.MONSTER_ID and b.RANK > a.RANK and b.ATTACK < a.ATTACK", 2).empty(), "a higher rank does not make them weaker");
        check(ranks("Lao-Shan Lung").size() == 1 && ranks("Lao-Shan Lung").front().starts_with("1 "), "Lao-Shan Lung comes in low rank only");
        check(ranks("White Fatalis").size() == 2 && ranks("White Fatalis").front().starts_with("2 "), "White Fatalis comes in high and G rank");

        const auto top = [&](const int weapon_class, const std::string& name, const int position) {
            return number(database, std::format("select TOP from MOVE_HIT h join MOVE m on m.ID = h.MOVE_ID where m.CLASS = {} and m.NAME = '{}' and h.POSITION = {}", weapon_class, name, position));
        };
        check(top(0, "slash_0", 0) == 377 && top(0, "side", 0) == 227 && top(9, "slam", 0) == 417, std::format("the tops {}, {} and {}", top(0, "slash_0", 0), top(0, "side", 0), top(9, "slam", 0)));
        check(number(database, "select count(*) from MOVE_HIT where (KIND = 'blade') <> (TOP is not null)") == 0, "only a blade has a top");
    }

    void statuses_of_the_game(const common::sqlite_database& database) {
        const auto statuses = [&](const std::string& name) {
            return rows(database, "select STATUS, THRESHOLD, DRAIN_FRAMES, DRAIN, GROWTH from MONSTER_STATUS s join MONSTER m on m.ID = s.MONSTER_ID where m.NAME = '" + name + "' order by STATUS", 5);
        };
        check(statuses("Rathian") == std::vector<std::string>{"paralysis 110 300 5 75", "sleep 150 300 5 50", "stun 120 300 5 75"}, "what stops Rathian");
        check(statuses("Diablos") == std::vector<std::string>{"paralysis 200 450 5 75", "sleep 150 300 5 25", "stun 150 450 5 50"}, "what stops Diablos");
        check(statuses("Fatalis").size() == 2 && statuses("Fatalis").back().starts_with("sleep"), "nothing stuns Fatalis");
        check(statuses("Lao-Shan Lung").empty(), "nothing stops Lao-Shan Lung");
        check(number(database, "select count(*) from MONSTER_STATUS where THRESHOLD < 1 or DRAIN_FRAMES < 1 or DRAIN < 1 or GROWTH < 0") == 0, "a status that never comes is not there");

        const auto rage = [&](const std::string& name) {
            return rows(database, "select THRESHOLD, LENGTH, round(DEFENCE, 2), FACTOR_0, FACTOR_6, FACTOR_7, FACTOR_8, FACTOR_10 from MONSTER_RAGE r join MONSTER m on m.ID = r.MONSTER_ID where m.NAME = '" + name + "'", 8);
        };
        check(rage("Rathian") == std::vector<std::string>{"600 1800 1.0 1.0 1.0 3.0 0.25 0.25"}, "the rage of Rathian: " + (rage("Rathian").empty() ? "" : rage("Rathian").front()));
        check(rage("Rathalos").size() == 1 && rage("Rathalos").front().starts_with("600 3600 0.9 "), "Rathalos is harder in rage");
        // read by hand at +8 of their records
        const auto angry = [&](const std::string& name) { return rows(database, "select round(ATTACK, 2) from MONSTER_RAGE r join MONSTER m on m.ID = r.MONSTER_ID where m.NAME = '" + name + "'", 1); };
        check(angry("Rathian") == std::vector<std::string>{"1.3"} && angry("Tigrex") == std::vector<std::string>{"1.5"} && angry("Akantor") == std::vector<std::string>{"1.4"}, "how much harder they hit in rage");
        check(rage("Fatalis").size() == 1 && rage("Fatalis").front().starts_with("32000 1800 0.75 "), "Fatalis would need more damage than it has health");

        const auto health = [&](const std::string& name) { return rows(database, "select RANK, HEALTH from MONSTER_RANK r join MONSTER m on m.ID = r.MONSTER_ID where m.NAME = '" + name + "' order by RANK", 2); };
        check(health("Rathian") == std::vector<std::string>{"1 2800", "2 3000", "3 4200"}, "the health of Rathian");
        check(health("Fatalis") == std::vector<std::string>{"2 26666", "3 26666"}, "the health of Fatalis");
        check(number(database, "select count(*) from MONSTER_RANK where HEALTH < 400") == 0, "nothing large dies at once");
        // fifty minutes, some quests give less
        check(number(database, "select max(QUEST_FRAMES) from MONSTER_RANK") == 90000, "no quest is longer than fifty minutes");
        check(number(database, "select count(*) from MONSTER_RANK where QUEST_FRAMES < 36000 or QUEST_FRAMES % 1800 <> 0") == 0, "a quest takes whole minutes, at least twenty");

        const auto stun = [&](const std::string& name) {
            const std::vector<std::string> found = rows(database, "select group_concat(STUN, ' ') from (select STUN from MONSTER_PART p join MONSTER m on m.ID = p.MONSTER_ID where m.NAME = '" + name + "' order by POSITION)", 1);
            return found.empty() ? "" : found.front();
        };
        check(stun("Rathian").starts_with("100 0") && stun("Rajang").starts_with("50 0") && stun("Cephadrome").starts_with("80 0") && stun("Nargacuga").starts_with("100 0 0 30"), "the head takes the stun: " + stun("Nargacuga"));

        const auto hit = [&](const int weapon_class, const std::string& name) {
            const std::vector<std::string> found = rows(database, std::format("select group_concat(STUN, ' ') from (select STUN from MOVE_HIT h join MOVE m on m.ID = h.MOVE_ID where m.CLASS = {} and m.NAME = '{}' order by h.POSITION)", weapon_class, name), 1);
            return found.empty() ? "" : found.front();
        };
        check(hit(2, "golf_swing") == "45", "the stun of a golf swing: " + hit(2, "golf_swing"));
        check(hit(8, "pound") == "5 10", "the stun of a pound with a horn: " + hit(8, "pound"));
        check(rows(database, "select distinct CLASS from MOVE_HIT h join MOVE m on m.ID = h.MOVE_ID where STUN > 0 order by CLASS", 1) == std::vector<std::string>{"2", "8"}, "only Hammer and Hunting Horn stun");
        check(rows(database, "select NAME, BLAST_STUN from AMMO where BLASTS > 0 order by ID", 2)
                  == std::vector<std::string>{"Crag S Lv1 20", "Crag S Lv2 27", "Crag S Lv3 34", "Clust S Lv1 0", "Clust S Lv2 0", "Clust S Lv3 0"}, "the stun of explosions");
    }

    void words_and_combinations_of_the_game(const common::sqlite_database& database) {
        const auto text = [&database](const std::string& table, const std::string& name) {
            const std::vector<std::string> found = rows(database, "select DESCRIPTION from " + table + " where NAME = '" + name + "'", 1);
            return found.size() == 1 ? found.front() : std::string();
        };
        check(text("WEAPON", "Carbalite Sword+") == "Made with an abundance of Carbalite steel in a classic shape. Very powerful.", "a weapon shares the words of its line");
        check(text("WEAPON", "Chain Blitz") == "Experimental technology for rapid fire functions. Rapid Fire of Normal S Lv1.", "the words of a bowgun");
        for (const std::string name : {"Leather Helm", "Leather Armor", "Leather Vambraces", "Leather Belt", "Green Pants"}) {
            check(!text("ARMOR_PIECES", name).empty(), "the words of " + name);
        }
        check(text("ARMOR_PIECES", "Leather Belt") == "Made from light materials on a base of leather. A basic belt aimed at the masses.", "the words of a belt");
        check(number(database, "select count(*) from WEAPON where DESCRIPTION = '' or DESCRIPTION like '%~%'") == 0, "every weapon has its words");
        check(number(database, "select count(*) from ARMOR_PIECES where DESCRIPTION = '' or DESCRIPTION like '%~%'") == 0, "every piece has its words");
        check(number(database, "select count(*) from DECORATIONS d join ITEM i on i.ID = d.ITEM_ID where i.NAME = d.NAME") == number(database, "select count(*) from DECORATIONS"), "a decoration is an item");

        const auto combined = [&database](const std::string& first, const std::string& second) {
            return rows(database, "select r.NAME, c.CHANCE, c.LEAST, c.MOST, c.ALCHEMY from COMBINATION c join ITEM a on a.ID = c.FIRST_ID join ITEM b on b.ID = c.SECOND_ID join ITEM r on r.ID = c.RESULT_ID"
                                  " where a.NAME = '" + first + "' and b.NAME = '" + second + "'", 5);
        };
        check(number(database, "select count(*) from COMBINATION") == 172, "the combinations of the game");
        check(combined("Herb", "Blue Mushroom") == std::vector<std::string>{"Potion 95 1 1 0"}, "a potion");
        check(combined("Huskberry", "Needleberry") == std::vector<std::string>{"Normal S Lv2 95 2 4 0"}, "ammo comes in more");
        check(combined("Frog", "Flute") == std::vector<std::string>{"Screamer 75 1 1 1"}, "alchemy");
        check(number(database, "select count(*) from COMBINATION where ALCHEMY") == 18, "the combinations of alchemy");
    }

    void monsters_of_the_game(const common::sqlite_database& database) {
        const std::string parts = "select CUT, IMPACT, SHOT, FIRE, WATER, ICE, THUNDER, DRAGON from MONSTER_PART p join MONSTER m on m.ID = p.MONSTER_ID where m.NAME = '";
        const std::vector<std::string> rathian = rows(database, parts + "Rathian' order by POSITION", 8);
        check(rathian.size() == 7 && rathian.front() == "80 70 60 0 15 15 20 35", "the parts of Rathian");
        check(rows(database, "select THRESHOLD, DRAIN_FRAMES, DRAIN, TICK_DAMAGE, LENGTH, TICK_FRAMES, GROWTH from MONSTER_POISON p join MONSTER m on m.ID = p.MONSTER_ID where m.NAME = 'Rathian'", 7)
                  == std::vector<std::string>{"200 150 10 20 1800 150 75"}, "the poison of Rathian");
        for (const std::string name : {"Pink Rathian", "Silver Rathalos", "Black Diablos", "Emerald Congalala", "Terra S.Ceanataur", "Yama Tsukami", "Ukanlos", "King Shakalaka", "Fatalis", "Crimson Fatalis", "White Fatalis", "Kushala Daora",
                                       "Rusted Kushala Daora", "Yian Garuga", "One-Eared Yian Garuga", "Rajang"}) {
            check(number(database, "select count(*) from MONSTER where NAME = '" + name + "'") == 1, name + " is there");
        }
        // which kind is which, from the quests and what is seen in them
        const std::vector<std::pair<std::string, int>> kinds = {{"Fatalis", 2}, {"Crimson Fatalis", 36}, {"White Fatalis", 71}, {"Kushala Daora", 54}, {"Rusted Kushala Daora", 60}, {"One-Eared Yian Garuga", 40}, {"Yian Garuga", 78}};
        for (const auto& [name, kind] : kinds) {
            check(number(database, "select ID from MONSTER where NAME = '" + name + "'") == kind, "the kind of " + name);
        }
        check(number(database, "select count(*) from MONSTER where NAME in ('Velociprey', 'Felyne', 'NO DATA', 'Rock', 'Cat Cart')") == 0, "no small monsters");
        check(number(database, "select count(*) from MONSTER where NAME = 'Treshi'") == 0, "the man of the treasure quests is no monster");
        check(number(database, "select count(*) from MONSTER where NAME like '%(%'") == 0, "no monster is numbered");
        // as the monster list of the game shows them, a subspecies has the picture of its species
        const std::vector<std::pair<std::string, int>> icons = {{"Rathian", 12}, {"Pink Rathian", 12}, {"Gold Rathian", 12}, {"Azure Rathalos", 11}, {"King Shakalaka", 52}, {"Vespoid Queen", 13}, {"Rajang", 26},
                                                                {"Fatalis", 36}, {"White Fatalis", 36}, {"Plum D.Hermitaur", 28}, {"Terra S.Ceanataur", 29}, {"One-Eared Yian Garuga", 22}, {"Nargacuga", 54},
                                                                {"Ash Lao-Shan Lung", 21}, {"Copper Blangonga", 24}, {"Blue Yian Kut-Ku", 7}};
        for (const auto& [name, icon] : icons) {
            check(number(database, "select ICON from MONSTER where NAME = '" + name + "'") == icon, "the picture of " + name);
        }
        check(number(database, "select count(*) from MONSTER m where not exists (select 1 from ICONS i where i.NAME = 'monster_' || m.ICON and i.SIZE = 36 and i.WIDTH = 36 and i.HEIGHT = 36)") == 0,
              "every monster has its picture");
        check(number(database, "select count(*) from MONSTER m where not exists (select 1 from MONSTER_PART p where p.MONSTER_ID = m.ID)") == 0, "every monster has a part");
        check(number(database, "select count(*) from MONSTER m where not exists (select 1 from MONSTER_POISON p where p.MONSTER_ID = m.ID)") == 0, "every monster has its poison");
        check(number(database, "select THRESHOLD from MONSTER_POISON p join MONSTER m on m.ID = p.MONSTER_ID where m.NAME = 'Yian Garuga'") == -1, "Yian Garuga cannot be poisoned");
        check(number(database, "select count(*) from MONSTER_PART p join MONSTER m on m.ID = p.MONSTER_ID where m.NAME = 'Kirin' and CUT = 100 and IMPACT = 100 and SHOT = 100") == 0,
              "the parts Kirin does not use are left out");
        check(number(database, "select count(*) from MONSTER m where not exists (select 1 from MONSTER_BODY b where b.MONSTER_ID = m.ID)") == 0, "every monster has a body");
        check(rows(database, "select RADIUS, FROM_X = TO_X and FROM_Y = TO_Y and FROM_Z = TO_Z from MONSTER_BODY b join MONSTER m on m.ID = b.MONSTER_ID where m.NAME = 'Giadrome'", 2) == std::vector<std::string>{"126.0 1"},
              "Giadrome is one ball, 1.4 times as big as in its table");
        // read from the memory of the running game
        check(rows(database, "select RADIUS from MONSTER_BODY b join MONSTER m on m.ID = b.MONSTER_ID where m.NAME = 'Akantor' order by POSITION limit 6", 1)
                  == std::vector<std::string>{"255.0", "172.5", "165.0", "112.5", "105.0", "144.0"}, "Akantor is half as big again as in its table");
        check(number(database, "select count(*) from (select min(min(FROM_Y, TO_Y)) as LOW from MONSTER_BODY group by MONSTER_ID) where LOW < -150") == 0, "nobody usually stands in the ground");
        // from the first sphere to the last, across and along, as they usually stand
        const std::string size = "select round(max(max(FROM_X, TO_X) + RADIUS) - min(min(FROM_X, TO_X) - RADIUS)), round(max(max(FROM_Z, TO_Z) + RADIUS) - min(min(FROM_Z, TO_Z) - RADIUS))"
                                 " from MONSTER_BODY b join MONSTER m on m.ID = b.MONSTER_ID where m.NAME = '";
        const std::map<std::string, std::string> sizes = {{"Rathian", "1015.0 1443.0"}, {"Gold Rathian", "1183.0 1449.0"}, {"Tigrex", "786.0 1485.0"}, {"Rajang", "495.0 769.0"}, {"Lao-Shan Lung", "1725.0 6338.0"}};
        for (const auto& [name, expected_size] : sizes) {
            const std::vector<std::string> found = rows(database, size + name + "'", 2);
            check(found == std::vector{expected_size}, std::format("{} is {} wide and long, found {}", name, expected_size, found.front()));
        }
        check(rows(database, "select m.NAME || ' ' || p.POSITION from MONSTER_PART p join MONSTER m on m.ID = p.MONSTER_ID where not exists (select 1 from MONSTER_BODY b where b.MONSTER_ID = m.ID and b.PART = p.POSITION)"
                             " order by m.NAME, p.POSITION", 1)
                  == std::vector<std::string>{"Blangonga 5", "Blangonga 6", "Congalala 5", "Congalala 6", "Copper Blangonga 5", "Copper Blangonga 6", "Crimson Fatalis 4", "Emerald Congalala 5", "Emerald Congalala 6", "Fatalis 4",
                                              "Gypceros 3", "Khezu 3", "Purple Gypceros 3", "Rajang 5", "Rajang 6", "Red Khezu 3", "White Fatalis 4"}, "the parts nothing hits");
        check(number(database, "select CUT from MONSTER_PART p join MONSTER m on m.ID = p.MONSTER_ID where m.NAME = 'Velocidrome' and POSITION = 0") == 100, "a real part of 100 stays");
    }

    // the melody list of the game: name, notes as they are played by the number of their colour
    struct melody {
        std::string name;
        std::string notes;
    };

    const std::vector<melody> melodies = {
        {"Movement Speed Up", "11"}, {"Movement Speed Up", "22"}, {"Attack Up [Lo]", "15"}, {"Attack Up [Hi]", "255"}, {"Defense Up [Lo]", "54"}, {"Defense Up [Hi]", "565"},
        {"Defense Up [Hi]", "5772"}, {"Health Inc [Lo]", "531"}, {"Health Inc [Mid]", "557"}, {"Health Inc [Hi]", "5352"}, {"Wind Reduce", "335"}, {"Wind Cancel", "336"},
        {"Wind Cancel", "373"}, {"Wind All Cancel", "3342"}, {"No Stamina Loss [Lo]", "13"}, {"No Stamina Loss [Hi]", "233"}, {"Clairvoyance", "337"}, {"Health Rec [Lo]", "26"},
        {"Health Rec [Mid]", "624"}, {"Health Rec [High]", "6627"}, {"HealthRec[Mid]&Deodorant", "617"}, {"HealthRec[Lo]&Antidote", "16"}, {"HealthRec[Mid]&Antidote", "6323"},
        {"Recover Spd Up [Lo]", "664"}, {"Recover Spd Up [Hi]", "6562"}, {"Heavenly Protection", "6424"}, {"No Cold & Snow Res", "774"}, {"No Heat", "767"}, {"Hear Protect [Lo]", "775"},
        {"Hear Protect [Hi]", "7762"}, {"No Faint", "732"}, {"No Paralysis", "744"}, {"No Quakes", "747"}, {"Element Attack Up", "4341"}, {"Fire Res Up [Lo]", "45"}, {"Fire Res Up [Hi]", "431"},
        {"Water Res Up [Lo]", "432"}, {"Water Res Up [Hi]", "4331"}, {"Thunder Res Up [Lo]", "472"}, {"Thunder Res Up [Hi]", "443"}, {"Ice Res Up [Lo]", "417"}, {"Ice Res Up [Lo]", "461"},
        {"Ice Res Up [Hi]", "427"}, {"Ice Res Up [Hi]", "462"}, {"Dragon Res Up [Lo]", "14"}, {"Dragon Res Up [Hi]", "244"}, {"Supersonic Waves", "444"}};

    void songs_of_the_game(const common::sqlite_database& database) {
        check(rows(database, "select printf('%06X', COLOUR) from NOTE order by ID", 1) == std::vector<std::string>{"FFFFFF", "F011EE", "2028FF", "FFFF00", "FF0000", "00FF00", "80BFFF"}, "the seven colours");
        check(number(database, "select count(distinct WEAPON_ID) from WEAPON_NOTES") == number(database, "select count(*) from WEAPON where CLASS = 8")
                  && number(database, "select count(*) from WEAPON where CLASS = 8") == 95, "95 horns with notes");
        check(number(database, "select count(*) from (select WEAPON_ID from WEAPON_NOTES group by WEAPON_ID having count(distinct NOTE_ID) <> 3)") == 0, "three different notes on each");
        const std::string songs = "select NAME, (select group_concat(NOTE_ID, '') from (select NOTE_ID from SONG_NOTES n where n.SONG_ID = s.ID order by POSITION)) from SONG s";
        const std::vector<std::string> found = rows(database, songs, 2);
        check(found.size() == 47 && melodies.size() == 47, "47 songs");
        for (const melody& one : melodies) {
            check(std::ranges::contains(found, one.name + " " + one.notes), one.name + " " + one.notes + " is there");
        }
        check(rows(database, "select distinct EFFECT, NAME from SONG where EFFECT in (0, 1, 2, 30) order by EFFECT", 2)
                  == std::vector<std::string>{"0 Movement Speed Up", "1 Attack Up [Lo]", "2 Attack Up [Hi]", "30 Element Attack Up"}, "the effects the damage uses");
    }
}

int main() {
    overlay_reads_by_address();
    monsters_have_unique_names();
    moves_come_out_of_the_code();
    const char* file = std::getenv("SETSMITH_DB");
    const bool with_game = file != nullptr && std::filesystem::exists(file);
    if (with_game) {
        try {
            const common::sqlite_database database = common::sqlite_database::open_read_only(file);
            monsters_of_the_game(database);
            fights_of_the_game(database);
            words_and_combinations_of_the_game(database);
            statuses_of_the_game(database);
            songs_of_the_game(database);
            moves_of_the_game(database);
            shots_of_the_game(database);
        }
        catch (const std::exception& error) {
            check(false, error.what());
        }
    }
    std::cout << checks - failures << "/" << checks << " checks passed" << (with_game ? "" : ", no game data") << "\n";
    return failures > 0 ? 1 : with_game ? 0 : 77;
}
