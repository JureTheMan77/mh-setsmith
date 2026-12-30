#include "sqlite_database.h"
#include "common/string_tools.h"
#include "sqlite_error.h"

#include <stdexcept>
#include <string>
#include <sqlite3.h>

namespace {
    // the game data are read while the fights are written
    constexpr int WAIT_FOR_OTHERS_MS = 5000;

    std::string first_line(const std::string_view sql) {
        const size_t end = sql.find('\n');
        return std::string(end == std::string_view::npos ? sql : sql.substr(0, end));
    }

    // the extended code of a first look into the file
    int read_something(sqlite3* database) {
        return sqlite3_exec(database, "PRAGMA schema_version", nullptr, nullptr, nullptr) == SQLITE_OK ? SQLITE_OK : sqlite3_extended_errcode(database);
    }
}

namespace common {
    void sqlite_database::closer::operator()(sqlite3* database) const {
        sqlite3_close_v2(database);
    }

    sqlite_database::sqlite_database(sqlite3* opened) : database(opened) {
    }

    sqlite_database sqlite_database::open(const std::filesystem::path& file, const int flags) {
        sqlite3* opened = nullptr;
        const int code = sqlite3_open_v2(util::string_tools::path_text(file).c_str(), &opened, flags, nullptr);
        // the handle exists even when opening fails and has to be closed
        sqlite_database result(opened);
        if (code != SQLITE_OK) {
            throw sqlite_error(opened != nullptr ? sqlite3_extended_errcode(opened) : code, "Cannot open the database " + util::string_tools::path_text(file) + ": " + (opened != nullptr ? sqlite3_errmsg(opened) : sqlite3_errstr(code)));
        }
        return result;
    }

    sqlite_database sqlite_database::open_read_only(const std::filesystem::path& file) {
        sqlite_database result = open(file, SQLITE_OPEN_READONLY);
        sqlite3_busy_timeout(result.database.get(), WAIT_FOR_OTHERS_MS);
        // every other error is told by the first use
        if (read_something(result.database.get()) == SQLITE_READONLY_ROLLBACK) {
            recover(file);
        }
        return result;
    }

    void sqlite_database::recover(const std::filesystem::path& file) {
        // SQLite does it before the first read
        const sqlite_database writer = open_for_writing(file);
        if (read_something(writer.database.get()) != SQLITE_OK) {
            throw sqlite_error(sqlite3_extended_errcode(writer.database.get()), "Cannot recover the database " + util::string_tools::path_text(file) + ": " + sqlite3_errmsg(writer.database.get()));
        }
    }

    sqlite_database sqlite_database::create_new(const std::filesystem::path& file) {
        if (std::filesystem::exists(file)) {
            throw std::runtime_error("The database " + util::string_tools::path_text(file) + " already exists");
        }
        sqlite_database result = open(file, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
        // SQLite checks foreign keys only when asked to, per connection
        result.execute("PRAGMA foreign_keys = ON");
        return result;
    }

    sqlite_database sqlite_database::open_for_writing(const std::filesystem::path& file) {
        sqlite_database result = open(file, SQLITE_OPEN_READWRITE);
        sqlite3_busy_timeout(result.database.get(), WAIT_FOR_OTHERS_MS);
        result.execute("PRAGMA foreign_keys = ON");
        return result;
    }

    sqlite_database sqlite_database::open_or_create(const std::filesystem::path& file) {
        sqlite_database result = open(file, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
        result.execute("PRAGMA foreign_keys = ON");
        return result;
    }

    void sqlite_database::execute(const std::string_view sql) {
        char* message = nullptr;
        const std::string text(sql);
        const int code = sqlite3_exec(database.get(), text.c_str(), nullptr, nullptr, &message);
        if (code != SQLITE_OK) {
            const std::string reason = message != nullptr ? message : sqlite3_errstr(code);
            sqlite3_free(message);
            throw sqlite_error(sqlite3_extended_errcode(database.get()), "SQL failed: " + reason + " in: " + first_line(sql));
        }
    }

    sqlite_statement sqlite_database::prepare(const std::string_view sql) const {
        sqlite3_stmt* prepared = nullptr;
        const int code = sqlite3_prepare_v2(database.get(), sql.data(), static_cast<int>(sql.size()), &prepared, nullptr);
        if (code != SQLITE_OK) {
            sqlite3_finalize(prepared);
            throw sqlite_error(sqlite3_extended_errcode(database.get()), "Cannot prepare SQL: " + std::string(sqlite3_errmsg(database.get())) + " in: " + first_line(sql));
        }
        return sqlite_statement(prepared);
    }
} // common
