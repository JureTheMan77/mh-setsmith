//
// Created by jure on 21. 02. 26.
//

#ifndef MHFU_SET_SEARCH_ALL_SKILL_THRESHOLDS_H
#define MHFU_SET_SEARCH_ALL_SKILL_THRESHOLDS_H
#include <string>
#include <utility>
#include <vector>

#include "skill_threshold.h"

namespace data_structures {
    class skill_with_thresholds {
    private:
        //// these fields cannot be changed
        int id = 0;
        std::string name;
        std::shared_ptr<std::vector<skill_threshold>> skill_thresholds;
        ////
    public:
        skill_with_thresholds(const int id, std::string name)
            : id(id), name(std::move(name)) {
            skill_thresholds = std::make_shared<std::vector<skill_threshold>>();
        }

        skill_with_thresholds(const int id, std::string name, const std::vector<skill_threshold>& skill_thresholds)
            : id(id), name(std::move(name)), skill_thresholds(std::make_shared<std::vector<skill_threshold>>(skill_thresholds)) {
        }

        [[nodiscard]] int get_id() const {
            return id;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] std::shared_ptr<std::vector<skill_threshold>> get_skill_thresholds() const {
            return skill_thresholds;
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_ALL_SKILL_THRESHOLDS_H
