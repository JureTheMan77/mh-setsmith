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
        return game::read_moves({eboot, task}, {{0, {{1401, 100}}}}, {source});
    }

    void moves_come_out_of_the_code() {
        const std::vector<game::move> moves = read_one(code + 8, code + 20, code + 28);
        check(moves.size() == 1 && moves.front().length == 94, "a move is its blend and the rest of the animation");
        const game::move& swing = moves.front();
        check(swing.hits.size() == 1 && swing.hits.front().at == 14 && swing.hits.front().power == 46 && swing.hits.front().freeze == 5 && swing.hits.front().spirit == 28, "the hit with its unit");
        check(swing.next.size() == 1 && swing.next.front().at == 30 && swing.next.front().name == "swing", "the window with its unit");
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
        // the window of the code with the blend of the move before it
        const std::vector<edge> edges = {
            {0, "side", "up_after_side", "76 0"}, {0, "side_after_charge", "dodge", "84 0"}, {0, "charge", "slash_3", "38 80"}, {0, "charge_after_side", "slash_3_after_side", "4 80"},
            {0, "charge_after_up", "slash_2", "48 60"}, {0, "slash_3", "side_after_charge", "50 0"}, {2, "charge", "release_2", "40 60"}, {2, "third_swing", "golf_swing", "62 0"},
            {2, "dodge", "charge", "42 0"}, {3, "thrust", "second_thrust", "40 0"}, {3, "hop", "thrust", "32 0"}, {4, "dodge", "rising_after_dodge", "46 0"}, {6, "spin", "dodge", "66 0"},
            {7, "bounce", "slash_after_bounce", "22 0"}, {8, "bounce", "right_after_bounce", "32 0"}, {9, "thrust", "shot", "40 0"}, {9, "hop", "quick_reload", "32 0"}, {9, "guard", "wyvern_fire", "19 0"},
            {0, "side", "idle", "196 0"}, {0, "idle", "side", "0 0"}};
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
            {0, "side_after_charge", {"64 36 5 0 100"}}, {0, "slash_3", {"38 110 5 0 130"}}, {2, "release_2", {"22 20 3 0 100", "76 76 3 0 100"}}, {6, "spin", {"20 15 2 0 100", "28 10 2 0 100", "38 6 2 0 100", "68 15 2 0 100", "72 10 1 0 100", "82 6 1 0 100"}},
            {7, "slash", {"50 33 1 28 100"}}, {8, "pound", {"26 15 3 0 100", "86 48 3 0 100"}}};
        for (const hits& one : all) {
            check(rows(database, std::format("select h.AT, h.POWER, h.FREEZE, h.SPIRIT, h.FACTOR from MOVE_HIT h join MOVE m on m.ID = h.MOVE_ID where m.CLASS = {} and m.NAME = '{}' order by h.POSITION", one.weapon_class, one.name), 5) == one.expected,
                  std::format("class {}: the hits of {}", one.weapon_class, one.name));
        }
        check(number(database, "select count(*) from MOVE_HIT h join MOVE m on m.ID = h.MOVE_ID where m.CLASS = 6 and m.NAME = 'demon_dance'") == 11, "the demon dance hits eleven times");
        check(rows(database, "select KIND, AT from MOVE_HIT h join MOVE m on m.ID = h.MOVE_ID where m.CLASS = 9 and m.NAME in ('shot', 'reload', 'wyvern_fire') order by m.NAME, h.POSITION", 2)
                  == std::vector<std::string>{"reload 46", "shell 2", "wyvern 150"}, "shells, the reload and Wyvern's Fire");
        check(number(database, "select count(distinct CLASS) from MOVE") == 8, "the eight blade classes with chains");
        check(number(database, "select count(*) from MOVE m where NAME not in ('idle', 'bounce', 'demon_mode') and not exists (select 1 from MOVE_NEXT n where n.NEXT_ID = m.ID)") == 0, "every move can be reached");
        check(number(database, "select count(*) from MOVE m where not exists (select 1 from MOVE_NEXT n where n.MOVE_ID = m.ID)") == 0, "every move goes on");
        check(number(database, "select count(*) from MOVE_NEXT n join MOVE m on m.ID = n.MOVE_ID where n.AT < 0 or n.AT > m.LENGTH") == 0, "every window is inside its move");
        check(number(database, "select count(*) from MOVE_HIT h join MOVE m on m.ID = h.MOVE_ID where h.AT < 0 or h.AT > m.LENGTH") == 0, "every hit is inside its move");
        check(rows(database, "select f.NAME, t.NAME, n.SPIRIT_FROM, n.SPIRIT_TO from MOVE_NEXT n join MOVE f on f.ID = n.MOVE_ID join MOVE t on t.ID = n.NEXT_ID where f.NAME = 'idle' and t.NAME like 'spirit%' order by t.NAME", 4)
                  == std::vector<std::string>{"idle spirit_slash 15 100", "idle spirit_slash_empty 0 14"}, "the gauge a spirit slash needs");
        check(rows(database, "select VALUE from CODE_VALUE where NAME in ('sharpen.effect', 'sharpen.skip_from', 'sharpen.skip_to') order by NAME", 1) == std::vector<std::string>{"260.0", "98.0", "238.0"}, "the sharpening");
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

    void monsters_of_the_game(const common::sqlite_database& database) {
        const std::string parts = "select CUT, IMPACT, SHOT, FIRE, WATER, ICE, THUNDER, DRAGON from MONSTER_PART p join MONSTER m on m.ID = p.MONSTER_ID where m.NAME = '";
        const std::vector<std::string> rathian = rows(database, parts + "Rathian' order by POSITION", 8);
        check(rathian.size() == 7 && rathian.front() == "80 70 60 0 15 15 20 35", "the parts of Rathian");
        check(rows(database, "select THRESHOLD, DRAIN_FRAMES, DRAIN, TICK_DAMAGE, LENGTH, TICK_FRAMES, GROWTH from MONSTER_POISON p join MONSTER m on m.ID = p.MONSTER_ID where m.NAME = 'Rathian'", 7)
                  == std::vector<std::string>{"200 150 10 20 1800 150 75"}, "the poison of Rathian");
        for (const std::string name : {"Pink Rathian", "Silver Rathalos", "Black Diablos", "Emerald Congalala", "Terra S.Ceanataur", "Yama Tsukami", "Ukanlos"}) {
            check(number(database, "select count(*) from MONSTER where NAME = '" + name + "'") == 1, name + " is there");
        }
        check(number(database, "select count(*) from MONSTER where NAME in ('Velociprey', 'Felyne', 'NO DATA', 'Rock', 'Cat Cart')") == 0, "no small monsters");
        check(number(database, "select count(*) from MONSTER m where not exists (select 1 from MONSTER_PART p where p.MONSTER_ID = m.ID)") == 0, "every monster has a part");
        check(number(database, "select count(*) from MONSTER m where not exists (select 1 from MONSTER_POISON p where p.MONSTER_ID = m.ID)") == 0, "every monster has its poison");
        check(number(database, "select THRESHOLD from MONSTER_POISON p join MONSTER m on m.ID = p.MONSTER_ID where m.NAME = 'Yian Garuga'") == -1, "Yian Garuga cannot be poisoned");
        check(number(database, "select count(*) from MONSTER_PART p join MONSTER m on m.ID = p.MONSTER_ID where m.NAME = 'Kirin' and CUT = 100 and IMPACT = 100 and SHOT = 100") == 0,
              "the parts Kirin does not use are left out");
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
            songs_of_the_game(database);
            moves_of_the_game(database);
        }
        catch (const std::exception& error) {
            check(false, error.what());
        }
    }
    std::cout << checks - failures << "/" << checks << " checks passed" << (with_game ? "" : ", no game data") << "\n";
    return failures > 0 ? 1 : with_game ? 0 : 77;
}
