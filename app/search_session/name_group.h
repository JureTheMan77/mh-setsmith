//
// A named group of names a picker can show on its own
//

#ifndef MHFU_APP_NAME_GROUP_H
#define MHFU_APP_NAME_GROUP_H

#include <string>
#include <utility>
#include <vector>

namespace user_data {
    class name_group {
    private:
        //// these fields cannot be changed
        std::string name;
        std::vector<std::string> names;
        ////

    public:
        name_group(std::string name, std::vector<std::string> names) : name(std::move(name)), names(std::move(names)) {
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] const std::vector<std::string>& get_names() const {
            return names;
        }

        bool operator==(const name_group&) const = default;
    };
} // user_data

#endif //MHFU_APP_NAME_GROUP_H
