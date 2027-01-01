#include "later_fights.h"

#include <array>
#include <format>
#include <ranges>
#include <string>
#include <string_view>

#include "common/sqlite_database.h"
#include "common/sqlite_statement.h"
#include "common/string_tools.h"

namespace {
    // children of nothing else, so any order does
    constexpr std::array<std::string_view, 6> tables = {"MONSTER_FIGHT", "MONSTER_BODY", "MONSTER_STATUS", "MONSTER_STANCE", "MONSTER_ATTACK", "MONSTER_BREAK"};
    constexpr std::array<std::string_view, 6> walks = {"ROUTE_WALK", "ROUTE_STEP", "ROUTE_AREA", "ROUTE_WAY", "ROUTE_STOP", "ROUTE_TURN"}; // a turn belongs to its stops;

    // the other Rajang is simulated with the first
    constexpr std::string_view of_monster = " WHERE ROUTE_ID IN (SELECT R.ID FROM ROUTE R JOIN CREATURE C ON C.ID = R.CREATURE_ID WHERE C.NAME = ?1 OR C.NAME = ?1 || ' (Child of Destruction)')";

    void run_for(const common::sqlite_database& database, const std::string& sql, const std::string& monster) {
        common::sqlite_statement one = database.prepare(sql);
        one.bind(1, monster);
        static_cast<void>(one.step());
    }
}

void test_support::copy_without_fights(const std::filesystem::path& whole, const std::filesystem::path& later, const std::vector<std::string>& monsters) {
    std::filesystem::copy_file(whole, later, std::filesystem::copy_options::overwrite_existing);
    common::sqlite_database database = common::sqlite_database::open_for_writing(later);
    database.execute("BEGIN");
    for (const std::string_view table : tables) {
        if (monsters.empty()) {
            database.execute(std::format("DELETE FROM {}", table));
        }
        for (const std::string& monster : monsters) {
            run_for(database, std::format("DELETE FROM {} WHERE MONSTER_ID = (SELECT ID FROM MONSTER WHERE NAME = ?)", table), monster);
        }
    }
    for (const std::string_view table : walks | std::views::reverse) {
        if (monsters.empty()) {
            database.execute(std::format("DELETE FROM {}", table));
        }
        for (const std::string& monster : monsters) {
            run_for(database, std::format("DELETE FROM {}{}", table, of_monster), monster);
        }
    }
    database.execute("COMMIT");
}

void test_support::finish_fights_of(const std::string& monster, const std::filesystem::path& whole, const std::filesystem::path& later) {
    common::sqlite_database database = common::sqlite_database::open_for_writing(later);
    {
        common::sqlite_statement attach = database.prepare("ATTACH ? AS WHOLE");
        attach.bind(1, util::string_tools::path_text(whole));
        static_cast<void>(attach.step());
    }
    database.execute("BEGIN IMMEDIATE");
    for (const std::string_view table : tables) {
        run_for(database, std::format("INSERT INTO main.{0} SELECT * FROM WHOLE.{0} WHERE MONSTER_ID = (SELECT ID FROM MONSTER WHERE NAME = ?)", table), monster);
    }
    for (const std::string_view table : walks) {
        run_for(database, std::format("INSERT INTO main.{0} SELECT * FROM WHOLE.{0}{1}", table, of_monster), monster);
    }
    database.execute("COMMIT");
}
