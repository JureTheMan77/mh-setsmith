#include "skill_groups.h"

#include <algorithm>
#include <string>

namespace user_data {
    const std::vector<skill_group>& skill_groups() {
        static const std::vector<skill_group> groups = {
            {"Attack", {35, 14, 30, 31, 63, 94, 73, 98, 77, 12, 22, 23, 24, 32}},
            {"Survival", {36, 9, 10, 87, 88, 65, 33, 62, 76, 37, 16, 17, 18, 58}},
            {"Resistances", {42, 43, 44, 45, 46, 47, 48, 49, 95, 96, 97, 2, 3, 4, 5, 6, 7, 91, 75, 71, 70, 38, 50}},
            {"Blademaster", {11, 12, 13, 15, 16, 17, 18, 77, 92, 74, 73, 98}},
            {"Bowgun", {20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 67, 93, 99, 66, 73, 60}},
            {"Bow", {22, 23, 24, 82, 83, 84, 85, 86, 98, 93, 60}},
            {"Gathering", {52, 53, 56, 69, 54, 55, 41}},
            {"Items", {19, 32, 34, 58, 59, 61, 60, 64, 40, 81, 68, 72}},
            {"Other", {51, 57, 90, 89, 8, 39, 78, 79, 80}},
        };
        return groups;
    }

    std::vector<name_group> threshold_groups(const std::vector<data_structures::skill_threshold>& thresholds) {
        std::vector<name_group> found;
        for (const skill_group& group : skill_groups()) {
            std::vector<std::string> names;
            for (const data_structures::skill_threshold& threshold : thresholds) {
                if (std::ranges::contains(group.get_skill_ids(), threshold.get_skill_id())) {
                    names.push_back(threshold.get_name());
                }
            }
            std::ranges::sort(names);
            names.erase(std::unique(names.begin(), names.end()), names.end());
            if (!names.empty()) {
                found.emplace_back(group.get_name(), std::move(names));
            }
        }
        return found;
    }
} // user_data
