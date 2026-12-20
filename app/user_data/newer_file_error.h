//
// the player's file was written by a newer program, so this one leaves it alone
//

#ifndef MHFU_APP_NEWER_FILE_ERROR_H
#define MHFU_APP_NEWER_FILE_ERROR_H
#include <format>
#include <stdexcept>
#include <string>

namespace user_data {
    class newer_file_error : public std::runtime_error {
    private:
        int version;

    public:
        newer_file_error(const int version, const int supported)
            : std::runtime_error(std::format("The saved searches were written by a newer version of the program (file version {}, this program knows {}), so they are left as they are.", version, supported)),
              version(version) {
        }

        [[nodiscard]] int get_version() const {
            return version;
        }
    };
} // user_data

#endif //MHFU_APP_NEWER_FILE_ERROR_H
