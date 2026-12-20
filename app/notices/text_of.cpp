#include "text_of.h"

#include <string>

#include <sqlite3.h>

#include "common/sqlite_error.h"
#include "iso/iso_error.h"
#include "save_game/save_error.h"
#include "user_data/newer_file_error.h"

namespace {
    using notices::file_use;
    using notices::notice_subject;

    std::string file_name(const notice_subject subject) {
        return subject == notice_subject::saved_data ? "The saved data file" : "The game data file";
    }

    // the game data comes from the ISO, so a file that cannot be read is imported again, except after an import that failed
    std::string file_sentence(const int primary_code, const notice_subject subject, const file_use use, const bool offer_import) {
        const std::string file = file_name(subject);
        const std::string again = subject == notice_subject::game_data && offer_import ? " Import it again." : "";
        switch (primary_code) {
        case SQLITE_NOTADB:
        case SQLITE_CORRUPT:
            return file + " is damaged." + again;
        case SQLITE_CANTOPEN:
            return file + " cannot be opened." + again;
        case SQLITE_BUSY:
        case SQLITE_LOCKED:
            return file + " is in use by another program.";
        case SQLITE_READONLY:
        case SQLITE_PERM:
            return file + " cannot be written.";
        case SQLITE_FULL:
            return "The disk is full.";
        default:
            return use == file_use::write ? file + " cannot be written." : file + " cannot be read." + again;
        }
    }

    std::string iso_sentence(const iso::iso_error::reason why) {
        switch (why) {
        case iso::iso_error::reason::cannot_open:
            return "The ISO cannot be opened.";
        case iso::iso_error::reason::not_iso:
            return "The file is not an ISO image.";
        case iso::iso_error::reason::not_fucomplete:
            return "This ISO is not FUComplete 1.4.0.";
        }
        return "The import failed.";
    }
}

notices::notice_text notices::text_of(const std::exception& failure, const notice_subject subject, const file_use use) {
    const std::string details = failure.what();
    // these two are written for the player already
    if (dynamic_cast<const save_game::save_error*>(&failure) != nullptr || dynamic_cast<const user_data::newer_file_error*>(&failure) != nullptr) {
        return {details, ""};
    }
    const auto* sqlite = dynamic_cast<const common::sqlite_error*>(&failure);
    switch (subject) {
    case notice_subject::game_data:
    case notice_subject::saved_data:
        return {file_sentence(sqlite != nullptr ? sqlite->get_primary_code() : SQLITE_ERROR, subject, use, true), details};
    case notice_subject::iso:
        if (const auto* wrong = dynamic_cast<const iso::iso_error*>(&failure)) {
            return {iso_sentence(wrong->get_reason()), details};
        }
        // the import writes the game data file
        if (sqlite != nullptr) {
            return {file_sentence(sqlite->get_primary_code(), notice_subject::game_data, file_use::write, false), details};
        }
        return {"The import failed.", details};
    case notice_subject::save_file:
        // reading a save also writes the user's file
        if (sqlite != nullptr) {
            return {file_sentence(sqlite->get_primary_code(), notice_subject::saved_data, use, true), details};
        }
        return {"The save file cannot be read.", details};
    case notice_subject::search:
        return {"The search failed.", details};
    }
    return {"The search failed.", details};
}
