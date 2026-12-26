//
// The player's file with the saved searches. An import never touches it, it has its own structure version.
//

#ifndef MHFU_APP_USER_FILE_H
#define MHFU_APP_USER_FILE_H

#include <filesystem>

#include "common/sqlite_database.h"

namespace user_data {
    class user_file {
    public:
        // the structure version this program writes into PRAGMA user_version
        static constexpr int VERSION = 10;

        // creates the file or brings an older one up to VERSION, a newer one throws newer_file_error and stays as it is
        [[nodiscard]] static common::sqlite_database open(const std::filesystem::path& file);
    };
} // user_data

#endif //MHFU_APP_USER_FILE_H
