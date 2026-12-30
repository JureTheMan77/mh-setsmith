//
// An error of SQLite that keeps its extended result code, what() stays the technical text.
//

#ifndef MHFU_SQLITE_ERROR_H
#define MHFU_SQLITE_ERROR_H

#include <stdexcept>
#include <string>

namespace common {
    class sqlite_error : public std::runtime_error {
    private:
        int code;

    public:
        sqlite_error(int extended_code, const std::string& what);

        [[nodiscard]] int get_code() const;

        // the primary result code, SQLITE_NOTADB and the like
        [[nodiscard]] int get_primary_code() const;

        // another program has the file for now
        [[nodiscard]] bool is_locked() const;
    };
} // common

#endif //MHFU_SQLITE_ERROR_H
