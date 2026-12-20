#include "sqlite_error.h"

namespace common {
    sqlite_error::sqlite_error(const int extended_code, const std::string& what) : std::runtime_error(what), code(extended_code) {
    }

    int sqlite_error::get_code() const {
        return code;
    }

    int sqlite_error::get_primary_code() const {
        return code & 0xFF;
    }
} // common
