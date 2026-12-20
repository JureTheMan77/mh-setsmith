//
// Where the SQLite file of the game data lies. Both programs use the same file and the same defaults.
//

#ifndef MHFU_DATABASE_LOCATION_H
#define MHFU_DATABASE_LOCATION_H
#include <filesystem>
#include <string>

namespace common {
    class database_location {
    public:
        // file name in the current directory when neither the option nor the variable gives one
        [[nodiscard]] static const std::string& default_file();
        // environment variable that names the file
        [[nodiscard]] static const std::string& variable();
        // the option wins over the variable, an empty value counts as none
        [[nodiscard]] static std::filesystem::path resolve(const std::string& from_option, const char* from_environment);
    };
} // common

#endif //MHFU_DATABASE_LOCATION_H
