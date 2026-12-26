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
#include <stdexcept>
#include <string>
#include <vector>

#include "common/sqlite_database.h"
#include "common/sqlite_statement.h"
#include "game/loaded_module.h"
#include "game/monster_reader.h"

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
    const char* file = std::getenv("SETSMITH_DB");
    const bool with_game = file != nullptr && std::filesystem::exists(file);
    if (with_game) {
        try {
            const common::sqlite_database database = common::sqlite_database::open_read_only(file);
            monsters_of_the_game(database);
            songs_of_the_game(database);
        }
        catch (const std::exception& error) {
            check(false, error.what());
        }
    }
    std::cout << checks - failures << "/" << checks << " checks passed" << (with_game ? "" : ", no game data") << "\n";
    return failures > 0 ? 1 : with_game ? 0 : 77;
}
