//
// Writing the statements into a SQLite file.
//

#ifndef MHFU_ASS_DB_DATABASE_H
#define MHFU_ASS_DB_DATABASE_H

#include <filesystem>
#include <iosfwd>
#include <string>
#include <vector>

namespace output {
    // Runs everything in one transaction in <target>.new and only then moves it over the target,
    // so a broken run leaves the earlier file as it was and no half database behind.
    void run(const std::filesystem::path& target, const std::vector<std::string>& structure, const std::vector<std::string>& rows, std::ostream& log);

    // The same statements as one script for the sqlite3 shell, what --sql prints.
    std::string script(const std::vector<std::string>& structure, const std::vector<std::string>& rows);
}

#endif //MHFU_ASS_DB_DATABASE_H
