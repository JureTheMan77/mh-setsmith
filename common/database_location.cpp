#include "database_location.h"

namespace common {
    const std::string& database_location::default_file() {
        static const std::string file = "setsmith.sqlite3";
        return file;
    }

    const std::string& database_location::variable() {
        static const std::string name = "SETSMITH_DB";
        return name;
    }

    std::filesystem::path database_location::resolve(const std::string& from_option, const char* from_environment) {
        if (!from_option.empty()) {
            return from_option;
        }
        if (from_environment != nullptr && *from_environment != '\0') {
            return from_environment;
        }
        return default_file();
    }
} // common
