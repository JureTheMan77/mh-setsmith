#include "problem_of.h"

#include <string>

#include <sqlite3.h>

#include "common/sqlite_error.h"
#include "iso/iso_error.h"

namespace {
    using enum notices::problem_kind;
    using notices::file_use;
    using notices::notice_subject;
    using notices::problem;
    using notices::problem_kind;

    // the game data comes from the ISO, so a file that cannot be read is imported again, except after an import that failed
    problem file_problem(const int primary_code, const notice_subject subject, const file_use use, const bool offer_import, const std::string& details) {
        const bool saved = subject == notice_subject::saved_data;
        const bool again = !saved && offer_import;
        switch (primary_code) {
        case SQLITE_NOTADB:
        case SQLITE_CORRUPT:
            return {saved ? saved_data_damaged : game_data_damaged, again, details};
        case SQLITE_CANTOPEN:
            return {saved ? saved_data_cannot_open : game_data_cannot_open, again, details};
        case SQLITE_BUSY:
        case SQLITE_LOCKED:
            return {saved ? saved_data_in_use : game_data_in_use, false, details};
        case SQLITE_FULL:
            return {disk_full, false, details};
        case SQLITE_READONLY:
        case SQLITE_PERM:
            break;
        default:
            if (use == file_use::read) {
                return {saved ? saved_data_cannot_read : game_data_cannot_read, again, details};
            }
        }
        return {saved ? saved_data_cannot_write : game_data_cannot_write, false, details};
    }

    problem_kind iso_problem(const iso::iso_error::reason why) {
        switch (why) {
        case iso::iso_error::reason::cannot_open:
            return iso_cannot_open;
        case iso::iso_error::reason::not_iso:
            return not_iso;
        case iso::iso_error::reason::not_fucomplete:
            return not_fucomplete;
        }
        return import_failed;
    }
}

notices::problem notices::problem_of(const std::exception& failure, const notice_subject subject, const file_use use) {
    const std::string details = failure.what();
    const auto* sqlite = dynamic_cast<const common::sqlite_error*>(&failure);
    switch (subject) {
    case notice_subject::game_data:
    case notice_subject::saved_data:
        return file_problem(sqlite != nullptr ? sqlite->get_primary_code() : SQLITE_ERROR, subject, use, true, details);
    case notice_subject::iso:
        if (const auto* wrong = dynamic_cast<const iso::iso_error*>(&failure)) {
            return {iso_problem(wrong->get_reason()), false, details};
        }
        // the import writes the game data file
        if (sqlite != nullptr) {
            return file_problem(sqlite->get_primary_code(), notice_subject::game_data, file_use::write, false, details);
        }
        return {import_failed, false, details};
    case notice_subject::save_file:
        // reading a save also writes the user's file
        if (sqlite != nullptr) {
            return file_problem(sqlite->get_primary_code(), notice_subject::saved_data, use, true, details);
        }
        return {save_cannot_read, false, details};
    case notice_subject::search:
        break;
    }
    return {search_failed, false, details};
}
