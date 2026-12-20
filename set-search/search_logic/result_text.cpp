//
// The text of solutions.txt, made from the sets of a search
//

#include "result_text.h"

#include <algorithm>
#include <format>
#include <map>
#include <utility>

#include "stat_altering_skills.h"

namespace search_logic {
    std::vector<std::string> set_texts(const std::vector<data_structures::armor_set>& sets, const data_structures::game_data& data) {
        // a set only holds decorations of the data, so every decoration serves as the lookup
        std::map<int, data_structures::decoration> lookup;
        for (const data_structures::decoration& decoration : data.get_decorations()) {
            lookup.emplace(decoration.get_id(), decoration);
        }
        std::vector<std::string> texts;
        texts.reserve(sets.size());
        for (const data_structures::armor_set& set : sets) {
            texts.push_back(set.to_string(lookup));
        }
        return texts;
    }

    std::vector<std::string> skill_point_lines(const std::vector<data_structures::armor_set>& sets, const data_structures::game_data& data) {
        const int torso_inc_skill_id = stat_altering_skills(data.get_skills()).get_torso_inc_skill_id();
        std::map<int, int> sums;
        for (const data_structures::armor_set& set : sets) {
            for (const auto& [skill_id, points] : set.get_sum_skill_points()) {
                if (skill_id != torso_inc_skill_id) {
                    sums[skill_id] += points;
                }
            }
        }
        std::vector<std::pair<int, int>> sorted(sums.begin(), sums.end());
        // highest first, equal sums by skill id
        std::ranges::sort(sorted, [](const std::pair<int, int>& a, const std::pair<int, int>& b) {
            return a.second != b.second ? a.second > b.second : a.first < b.first;
        });
        std::vector<std::string> lines;
        lines.reserve(sorted.size());
        for (const auto& [skill_id, points] : sorted) {
            const auto skill = data.get_skills().find(skill_id);
            const std::string name = skill == data.get_skills().end() ? std::to_string(skill_id) : skill->second.get_name();
            // six decimals, as std::to_string printed a double before C++26
            lines.push_back(std::format("{}: {} ({:.6f} per set)", name, points, points / static_cast<double>(sets.size())));
        }
        return lines;
    }
} // search_logic
