//
// A prepared SQLite statement. Positions of the parameters start at 1, columns of a row at 0, as in SQLite.
//

#ifndef MHFU_SQLITE_STATEMENT_H
#define MHFU_SQLITE_STATEMENT_H
#include <memory>
#include <string>
#include <string_view>

struct sqlite3_stmt;

namespace common {
    class sqlite_statement {
    private:
        struct finalizer {
            void operator()(sqlite3_stmt* statement) const;
        };

        //// these fields cannot be changed
        std::unique_ptr<sqlite3_stmt, finalizer> statement;
        ////

        [[noreturn]] void fail(int code, const std::string& what) const;

    public:
        // takes over the statement and finalizes it
        explicit sqlite_statement(sqlite3_stmt* prepared);

        void bind(int position, int value);
        void bind(int position, std::string_view value);
        void bind_null(int position);

        // true when a row is ready, false at the end
        [[nodiscard]] bool step();

        [[nodiscard]] int column_int(int column) const;
        [[nodiscard]] double column_double(int column) const;
        [[nodiscard]] std::string column_text(int column) const;
        // the bytes of a BLOB column
        [[nodiscard]] std::string column_blob(int column) const;
        [[nodiscard]] bool column_is_null(int column) const;
    };
} // common

#endif //MHFU_SQLITE_STATEMENT_H
