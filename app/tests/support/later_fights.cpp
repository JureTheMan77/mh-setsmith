#include "later_fights.h"

#include <array>
#include <string_view>

#include "common/sqlite_database.h"
#include "common/sqlite_statement.h"
#include "common/string_tools.h"

namespace {
    // children of nothing else, so any order does
    constexpr std::array<std::string_view, 6> tables = {"MONSTER_FIGHT", "MONSTER_BODY", "MONSTER_STATUS", "MONSTER_STANCE", "MONSTER_ATTACK", "MONSTER_BREAK"};
}

void test_support::copy_without_fights(const std::filesystem::path& whole, const std::filesystem::path& later, const std::vector<std::string>& monsters) {
    std::filesystem::copy_file(whole, later, std::filesystem::copy_options::overwrite_existing);
    common::sqlite_database database = common::sqlite_database::open_for_writing(later);
    database.execute("BEGIN");
    for (const std::string_view table : tables) {
        if (monsters.empty()) {
            database.execute("DELETE FROM " + std::string(table));
        }
        for (const std::string& monster : monsters) {
            common::sqlite_statement forget = database.prepare("DELETE FROM " + std::string(table) + " WHERE MONSTER_ID = (SELECT ID FROM MONSTER WHERE NAME = ?)");
            forget.bind(1, monster);
            static_cast<void>(forget.step());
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
        const std::string name(table);
        common::sqlite_statement copy = database.prepare("INSERT INTO main." + name + " SELECT * FROM WHOLE." + name + " WHERE MONSTER_ID = (SELECT ID FROM MONSTER WHERE NAME = ?)");
        copy.bind(1, monster);
        static_cast<void>(copy.step());
    }
    database.execute("COMMIT");
}
