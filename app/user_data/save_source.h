//
// Where the owned list came from: the save file, which of its hunters and when it was read.
//

#ifndef MHFU_APP_SAVE_SOURCE_H
#define MHFU_APP_SAVE_SOURCE_H

#include <string>
#include <utility>

namespace user_data {
    class save_source {
    private:
        //// these fields cannot be changed
        std::string path;
        int hunter; // 0 to 2
        std::string hunter_name;
        std::string read_at; // UTC, ISO 8601
        ////

    public:
        save_source(std::string path, const int hunter, std::string hunter_name, std::string read_at)
            : path(std::move(path)), hunter(hunter), hunter_name(std::move(hunter_name)), read_at(std::move(read_at)) {
        }

        [[nodiscard]] const std::string& get_path() const {
            return path;
        }

        [[nodiscard]] int get_hunter() const {
            return hunter;
        }

        [[nodiscard]] const std::string& get_hunter_name() const {
            return hunter_name;
        }

        [[nodiscard]] const std::string& get_read_at() const {
            return read_at;
        }
    };
} // user_data

#endif //MHFU_APP_SAVE_SOURCE_H
