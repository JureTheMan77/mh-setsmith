//
// A themed group of skills, by skill number
//

#ifndef MHFU_APP_SKILL_GROUP_H
#define MHFU_APP_SKILL_GROUP_H

#include <string>
#include <utility>
#include <vector>

namespace user_data {
    class skill_group {
    private:
        //// these fields cannot be changed
        std::string name;
        std::vector<int> skill_ids;
        ////

    public:
        skill_group(std::string name, std::vector<int> skill_ids) : name(std::move(name)), skill_ids(std::move(skill_ids)) {
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] const std::vector<int>& get_skill_ids() const {
            return skill_ids;
        }
    };
} // user_data

#endif //MHFU_APP_SKILL_GROUP_H
