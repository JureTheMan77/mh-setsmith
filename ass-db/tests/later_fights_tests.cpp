//
// The import without the fights and the fights of one monster after it, compared with the whole import in SETSMITH_DB. Needs the ISO in SETSMITH_ISO.
//

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <functional>
#include <iostream>
#include <iterator>
#include <mutex>
#include <set>
#include <sstream>
#include <stop_token>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "common/sqlite_database.h"
#include "common/sqlite_error.h"
#include "common/sqlite_statement.h"
#include "import/import_game.h"
#include "import/monster_fights.h"

namespace {
    constexpr int skipped = 77;
    int checks = 0;
    int failures = 0;

    void check(const bool passed, const std::string& what) {
        checks++;
        if (!passed) {
            failures++;
            std::cout << "FAIL " << what << "\n";
        }
    }

    using rows = std::vector<std::vector<std::string>>;

    const std::vector<std::string> route_tables = {"ROUTE_WALK", "ROUTE_STEP", "ROUTE_AREA", "ROUTE_WAY", "ROUTE_STOP", "ROUTE_TURN"};
    const std::vector<std::string> fight_tables = {"MONSTER_BODY", "MONSTER_STATUS", "MONSTER_STANCE", "MONSTER_ATTACK", "MONSTER_BREAK", "MONSTER_FIGHT"};

    std::vector<std::string> texts(const common::sqlite_database& database, const std::string& sql) {
        std::vector<std::string> out;
        common::sqlite_statement found = database.prepare(sql);
        while (found.step()) {
            out.push_back(found.column_text(0));
        }
        return out;
    }

    // blobs come out whole, column_text would end them at a zero
    rows rows_of(const common::sqlite_database& database, const std::string& table, const std::string& where = "") {
        const std::size_t columns = texts(database, "SELECT name FROM pragma_table_info('" + table + "')").size();
        rows out;
        common::sqlite_statement found = database.prepare("SELECT * FROM " + table + where);
        while (found.step()) {
            std::vector<std::string>& row = out.emplace_back();
            for (std::size_t column = 0; column < columns; column++) {
                const int at = static_cast<int>(column);
                row.push_back(found.column_is_null(at) ? "null" : found.column_blob(at));
            }
        }
        // some tables have no rowid to order by
        std::ranges::sort(out);
        return out;
    }

    // a copy of the import without the fights for every test
    class later_game {
    private:
        std::filesystem::path file;

    public:
        explicit later_game(const std::filesystem::path& imported) : file(imported) {
            file += ".copy";
            std::filesystem::copy_file(imported, file, std::filesystem::copy_options::overwrite_existing);
        }

        later_game(const later_game&) = delete;
        later_game& operator=(const later_game&) = delete;

        ~later_game() {
            std::error_code ignored;
            std::filesystem::remove(file, ignored);
        }

        [[nodiscard]] const std::filesystem::path& path() const { return file; }

        [[nodiscard]] rows fights_of(const std::string& monster) const { return fights_of(common::sqlite_database::open_read_only(file), monster); }

        [[nodiscard]] static rows fights_of(const common::sqlite_database& database, const std::string& monster) {
            rows out;
            for (const std::string& table : fight_tables) {
                std::ranges::move(rows_of(database, table, " WHERE MONSTER_ID = (SELECT ID FROM MONSTER WHERE NAME = '" + monster + "')"), std::back_inserter(out));
            }
            for (const std::string& table : route_tables) {
                std::ranges::move(rows_of(database, table, " WHERE ROUTE_ID IN (SELECT R.ID FROM ROUTE R JOIN CREATURE C ON C.ID = R.CREATURE_ID WHERE C.NAME = '" + monster + "')"), std::back_inserter(out));
            }
            return out;
        }
    };

    struct world {
        std::filesystem::path imported; // without the fights
        common::sqlite_database whole;
        importer::monster_fights fights;
    };

    void later_import_has_everything_but_fights(const world& game) {
        const common::sqlite_database later = common::sqlite_database::open_read_only(game.imported);
        const std::string names = "SELECT name FROM sqlite_schema WHERE type = 'table' ORDER BY name";
        check(texts(later, names) == texts(game.whole, names), "both imports have the same tables");
        for (const std::string& table : texts(game.whole, names)) {
            const rows whole = rows_of(game.whole, table);
            const bool of_fights = std::ranges::contains(fight_tables, table) || std::ranges::contains(route_tables, table);
            check(!whole.empty(), table + " has rows in the whole import");
            check(rows_of(later, table) == (of_fights ? rows() : whole), table + (of_fights ? " is empty" : " is as in the whole import"));
        }
    }

    // the quick one, one that gets angry and fights in another way in hard quests, and one that does neither
    void one_monster_is_as_in_the_whole_import(const world& game) {
        const later_game later(game.imported);
        for (const std::string monster : {"Gendrome", "Kirin", "Lao-Shan Lung"}) {
            int last = 0;
            int all_told = 0;
            game.fights.simulate(monster, later.path(), {.progress = [&](const int done, const int all) {
                check(done > last && done <= all, monster + " goes forward");
                last = done;
                all_told = all;
            }});
            check(last == all_told && last > 0, monster + " is told to be done");
            const rows expected = later_game::fights_of(game.whole, monster);
            check(expected.size() > 1 && later.fights_of(monster) == expected, monster + " fights as in the whole import");
        }
        check(rows_of(common::sqlite_database::open_read_only(later.path()), "MONSTER_FIGHT").size() == 3, "nobody else is written");
    }

    void a_stopped_monster_leaves_nothing(const world& game) {
        const later_game later(game.imported);
        std::stop_source stop;
        bool stopped = false;
        try {
            game.fights.simulate("Gendrome", later.path(), {.progress = [&](int, int) { stop.request_stop(); }, .stop = stop.get_token()});
        }
        catch (const importer::import_stopped&) {
            stopped = true;
        }
        check(stopped && later.fights_of("Gendrome").empty(), "a stopped monster leaves nothing");
        game.fights.simulate("Gendrome", later.path(), {});
        check(later.fights_of("Gendrome") == later_game::fights_of(game.whole, "Gendrome"), "the next try is as if there was no other");
    }

    void a_done_monster_is_left_alone(const world& game) {
        const later_game later(game.imported);
        game.fights.simulate("Gendrome", later.path(), {});
        const rows before = later.fights_of("Gendrome");
        bool fought = false;
        game.fights.simulate("Gendrome", later.path(), {.progress = [&](int, int) { fought = true; }});
        check(!fought && later.fights_of("Gendrome") == before, "a done monster is left alone");
    }

    // another program finishes the same monster while this one fights
    void a_monster_done_meanwhile_is_left_alone(const world& game) {
        const later_game later(game.imported);
        bool other = false;
        game.fights.simulate("Gendrome", later.path(), {.progress = [&](int, int) {
            if (!std::exchange(other, true)) {
                common::sqlite_database::open_for_writing(later.path()).execute("INSERT INTO MONSTER_FIGHT(MONSTER_ID) SELECT ID FROM MONSTER WHERE NAME = 'Gendrome'");
            }
        }});
        check(later.fights_of("Gendrome").size() == 1, "the rows of the other program stay as they are");
    }

    void every_thread_is_told(const world& game) {
        const later_game later(game.imported);
        std::mutex guard;
        std::multiset<std::thread::id> told;
        // first for the fights, then for its ways
        const std::size_t ways = std::stoul(texts(game.whole, "SELECT COUNT(*) FROM ROUTE WHERE CREATURE_ID = (SELECT ID FROM MONSTER WHERE NAME = 'Gendrome')").front());
        game.fights.simulate("Gendrome", later.path(), {.thread_started = [&] {
            const std::scoped_lock lock(guard);
            told.insert(std::this_thread::get_id());
        }, .threads = 3});
        check(told.size() == 3 + std::min(ways, std::size_t{3}) && std::set(told.begin(), told.end()).size() >= 3 && !told.contains(std::this_thread::get_id()), "every thread is told once");
    }

    // told at once, not after a whole monster
    void an_unwritable_file_is_told_before_the_fights(const world& game) {
        const later_game later(game.imported);
        using std::filesystem::perms;
        std::filesystem::permissions(later.path(), perms::owner_write | perms::group_write | perms::others_write, std::filesystem::perm_options::remove);
        bool fought = false;
        bool thrown = false;
        try {
            game.fights.simulate("Gendrome", later.path(), {.progress = [&](int, int) { fought = true; }});
        }
        catch (const common::sqlite_error&) {
            thrown = true;
        }
        std::filesystem::permissions(later.path(), perms::owner_write, std::filesystem::perm_options::add);
        check(thrown && !fought, "an unwritable file is told before the fights");
    }

    void an_unknown_monster_is_told(const world& game) {
        const later_game later(game.imported);
        bool thrown = false;
        try {
            game.fights.simulate("Nobody", later.path(), {});
        }
        catch (const std::invalid_argument&) {
            thrown = true;
        }
        check(thrown, "an unknown monster is told");
    }
}

// the name of a test runs only that one
int main(const int arguments, const char* const* const values) {
    const char* const iso = std::getenv("SETSMITH_ISO");
    const char* const whole = std::getenv("SETSMITH_DB");
    if (iso == nullptr || !std::filesystem::is_regular_file(iso) || whole == nullptr || !std::filesystem::is_regular_file(whole)) {
        std::cout << "SKIPPED, SETSMITH_ISO or SETSMITH_DB names no file\n";
        return skipped;
    }
    const std::filesystem::path imported = std::filesystem::path(whole).concat(".later");
    std::ostringstream log;
    importer::import_game(iso, imported, log, {}, importer::fights::later);
    check(!log.str().contains("fight") && !log.str().contains("following"), "an import without the fights says nothing of them");
    {
        const world game{imported, common::sqlite_database::open_read_only(whole), importer::monster_fights(iso)};
        const std::vector<std::pair<std::string, std::function<void(const world&)>>> tests = {
            {"later import", later_import_has_everything_but_fights}, {"one monster", one_monster_is_as_in_the_whole_import}, {"stopped", a_stopped_monster_leaves_nothing},
            {"done", a_done_monster_is_left_alone}, {"done meanwhile", a_monster_done_meanwhile_is_left_alone}, {"threads", every_thread_is_told}, {"unwritable", an_unwritable_file_is_told_before_the_fights}, {"unknown", an_unknown_monster_is_told}};
        for (const auto& [name, test] : tests) {
            if (arguments > 1 && name != values[1]) {
                continue;
            }
            try {
                test(game);
            }
            catch (const std::exception& error) {
                check(false, name + " threw " + error.what());
            }
        }
    }
    std::error_code ignored;
    std::filesystem::remove(imported, ignored);
    std::cout << checks - failures << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
