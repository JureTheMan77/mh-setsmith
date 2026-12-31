//
// What a Felyne of the kitchen can know.
//

#ifndef MHFU_APP_FELYNE_SKILL_ROW_H
#define MHFU_APP_FELYNE_SKILL_ROW_H

#include <string>
#include <utility>

namespace user_data {
    class felyne_skill_row {
    private:
        //// these fields cannot be changed
        std::string name;
        std::string description;
        ////

    public:
        felyne_skill_row(std::string name, std::string description)
            : name(std::move(name)), description(std::move(description)) {
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        // empty where the game has none
        [[nodiscard]] const std::string& get_description() const {
            return description;
        }
    };
} // user_data

#endif //MHFU_APP_FELYNE_SKILL_ROW_H
