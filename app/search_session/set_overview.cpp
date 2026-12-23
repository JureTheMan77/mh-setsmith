#include "set_overview.h"

#include <algorithm>

namespace user_data {
    set_overview overview_of(const data_structures::armor_set& set, const std::vector<std::string>& desired_thresholds) {
        std::vector<std::string> wanted;
        std::vector<std::string> penalties;
        std::vector<std::string> extras;
        for (const data_structures::skill_threshold& threshold : set.get_reached_thresholds()) {
            if (threshold.get_value() < 0) {
                penalties.push_back(threshold.get_name());
            }
            else if (std::ranges::contains(desired_thresholds, threshold.get_name())) {
                wanted.push_back(threshold.get_name());
            }
            else {
                extras.push_back(threshold.get_name());
            }
        }
        int decoration_count = 0;
        for (const auto* decorations : {&set.get_equipped_decorations(), &set.get_plate_decorations()}) {
            for (const auto& [id, count] : *decorations) {
                decoration_count += count;
            }
        }
        return {set.get_final_defence(), std::move(wanted), std::move(penalties), std::move(extras), set.has_torso_inc(), decoration_count};
    }
} // user_data
