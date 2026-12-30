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
        int supported;

    public:
        newer_file_error(const int version, const int supported)
            : std::runtime_error(std::format("the file has version {}, this program knows {}", version, supported)), version(version), supported(supported) {
        }

        [[nodiscard]] int get_version() const {
            return version;
        }

        [[nodiscard]] int get_supported() const {
            return supported;
        }
    };
} // user_data

#endif //MHFU_APP_NEWER_FILE_ERROR_H
