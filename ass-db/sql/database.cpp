#include "database.h"

#include <ostream>
#include <stdexcept>

#include "common/sqlite_database.h"
#include "common/string_tools.h"

namespace {
    std::string first_line(const std::string& statement) {
        const size_t end = statement.find('\n');
        return end == std::string::npos ? statement : statement.substr(0, end);
    }

    void fill(const std::filesystem::path& file, const std::vector<std::string>& structure, const std::vector<std::string>& rows, std::ostream& log) {
        common::sqlite_database database = common::sqlite_database::create_new(file);
        // SQLite runs the structure in the transaction too, so everything is kept or nothing
        database.execute("BEGIN");
        for (const std::string& one : structure) {
            log << "  " << first_line(one) << "\n";
            database.execute(one);
        }
        size_t done = 0;
        for (const std::string& one : rows) {
            database.execute(one);
            done++;
            if (done % 25 == 0 || done == rows.size()) {
                log << "\r  rows: " << done << " of " << rows.size() << " statements" << std::flush;
            }
        }
        log << "\n";
        database.execute("COMMIT");
    }

    // The journal of a program that was killed while it wrote would be rolled back into the new file. The old one is made whole first, it stays when the new one cannot take its place.
    void take_journal_away(const std::filesystem::path& target) {
        const std::filesystem::path journal = std::filesystem::path(target).concat("-journal");
        if (!std::filesystem::exists(journal)) {
            return;
        }
        try {
            common::sqlite_database::recover(target);
        }
        catch (const std::exception&) {
            // not even a database, the new one replaces it
        }
        std::filesystem::remove(journal);
    }
}

void output::run(const std::filesystem::path& target, const std::vector<std::string>& structure, const std::vector<std::string>& rows, std::ostream& log) {
    std::filesystem::path building = target;
    building += ".new";
    std::filesystem::path journal = building;
    journal += "-journal";
    // what an aborted run left behind is of no use, a stale journal would even be rolled back into the new file
    std::filesystem::remove(building);
    std::filesystem::remove(journal);
    try {
        fill(building, structure, rows, log);
        take_journal_away(target);
    }
    catch (...) {
        std::filesystem::remove(building);
        throw;
    }
    std::error_code error;
    std::filesystem::rename(building, target, error);
    if (error) {
        std::filesystem::remove(building);
        throw std::runtime_error("Cannot replace " + util::string_tools::path_text(target) + ": " + error.message());
    }
}

std::string output::script(const std::vector<std::string>& structure, const std::vector<std::string>& rows) {
    // the pragma has no effect inside a transaction, the transaction keeps a replay fast and whole
    std::string out = "PRAGMA foreign_keys = ON;\nBEGIN;\n";
    for (const std::string& statement : structure) {
        out += statement + ";\n";
    }
    out += "\n";
    for (const std::string& statement : rows) {
        out += statement + ";\n\n";
    }
    out += "COMMIT;\n";
    return out;
}
