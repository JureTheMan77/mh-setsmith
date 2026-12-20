//
// Created by jure on 21. 02. 26.
//

#ifndef MHFU_SET_SEARCH_SKILL_THRESHOLD_H
#define MHFU_SET_SEARCH_SKILL_THRESHOLD_H
#include <string>
#include <utility>

namespace data_structures {
    class skill_threshold {
    private:
        //// these fields cannot be changed
        int skill_id;
        int threshold_id;
        std::string name;
        int value;
        ////
    public:
        skill_threshold(const int skill_id, const int threshold_id, std::string  name, const int value)
            : skill_id(skill_id), threshold_id(threshold_id), name(std::move(name)), value(value) {
        }

        [[nodiscard]] int get_skill_id() const {
            return skill_id;
        }

        [[nodiscard]] int get_threshold_id() const {
            return threshold_id;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] int get_value() const {
            return value;
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_SKILL_THRESHOLD_H
