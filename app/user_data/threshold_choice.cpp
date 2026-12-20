#include "threshold_choice.h"

#include <algorithm>
#include <map>
#include <set>

#include "common/string_tools.h"

namespace user_data {
    namespace {
        // the level of each folded name
        std::map<std::string, const data_structures::skill_threshold*> by_name(const std::vector<data_structures::skill_threshold>& levels) {
            std::map<std::string, const data_structures::skill_threshold*> out;
            for (const data_structures::skill_threshold& level : levels) {
                out.emplace(util::string_tools::fold_case(level.get_name()), &level);
            }
            return out;
        }

        // the highest chosen value of each skill
        std::map<int, int> highest_values(const std::vector<std::string>& chosen, const std::map<std::string, const data_structures::skill_threshold*>& levels) {
            std::map<int, int> out;
            for (const std::string& name : chosen) {
                const auto found = levels.find(util::string_tools::fold_case(name));
                if (found == levels.end()) {
                    continue;
                }
                const auto [it, inserted] = out.try_emplace(found->second->get_skill_id(), found->second->get_value());
                if (!inserted) {
                    it->second = std::max(it->second, found->second->get_value());
                }
            }
            return out;
        }
    }

    std::vector<std::string> highest_per_skill(const std::vector<std::string>& chosen, const std::vector<data_structures::skill_threshold>& levels) {
        const auto named = by_name(levels);
        const std::map<int, int> highest = highest_values(chosen, named);
        std::set<int> kept_skills;
        std::vector<std::string> out;
        for (const std::string& name : chosen) {
            const auto found = named.find(util::string_tools::fold_case(name));
            if (found == named.end()) {
                out.push_back(name);
                continue;
            }
            const int skill = found->second->get_skill_id();
            if (found->second->get_value() == highest.at(skill) && kept_skills.insert(skill).second) {
                out.push_back(name);
            }
        }
        return out;
    }

    std::vector<std::string> blocked_by(const std::vector<std::string>& chosen, const std::vector<data_structures::skill_threshold>& levels) {
        const std::map<int, int> highest = highest_values(chosen, by_name(levels));
        std::vector<std::string> out;
        for (const data_structures::skill_threshold& level : levels) {
            const auto it = highest.find(level.get_skill_id());
            if (it != highest.end() && level.get_value() < it->second) {
                out.push_back(level.get_name());
            }
        }
        return out;
    }
} // user_data
