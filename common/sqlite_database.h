//
// An open SQLite file. Paths go to SQLite as UTF-8, so names with any characters work on every system.
//

#ifndef MHFU_SQLITE_DATABASE_H
#define MHFU_SQLITE_DATABASE_H
#include <filesystem>
#include <memory>
#include <string_view>

#include "sqlite_statement.h"

struct sqlite3;

namespace common {
    class sqlite_database {
    private:
        struct closer {
            void operator()(sqlite3* database) const;
        };

        //// these fields cannot be changed
        std::unique_ptr<sqlite3, closer> database;
        ////

        explicit sqlite_database(sqlite3* opened);

        static sqlite_database open(const std::filesystem::path& file, int flags);

    public:
        // never creates the file, so a wrong path is an error and not an empty database; waits for a writer
        // and takes back what one that was killed left half written
        [[nodiscard]] static sqlite_database open_read_only(const std::filesystem::path& file);
        // a new file with foreign keys enforced, an existing file is an error
        [[nodiscard]] static sqlite_database create_new(const std::filesystem::path& file);
        // the file as it is or a new one, with foreign keys enforced, for data the program keeps between runs
        [[nodiscard]] static sqlite_database open_or_create(const std::filesystem::path& file);

        // Takes back what a program that was killed while it wrote left half written, only a connection that may write can. Throws when it cannot.
        static void recover(const std::filesystem::path& file);

        // an existing file with foreign keys enforced; waits for other writers
        [[nodiscard]] static sqlite_database open_for_writing(const std::filesystem::path& file);

        // one or more statements that return no rows
        void execute(std::string_view sql);
        [[nodiscard]] sqlite_statement prepare(std::string_view sql) const;
    };
} // common

#endif //MHFU_SQLITE_DATABASE_H
