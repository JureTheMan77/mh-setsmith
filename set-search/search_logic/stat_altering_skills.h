//
// Created by jure on 1. 03. 26.
//

#ifndef MHFU_SET_SEARCH_STAT_ALTERING_SKILLS_H
#define MHFU_SET_SEARCH_STAT_ALTERING_SKILLS_H

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "../data_structures/armor_piece.h"
#include "../data_structures/skill_names.h"
#include "../data_structures/skill_with_thresholds.h"
#include "common/string_tools.h"

namespace search_logic {
    class stat_altering_skills {
    private:
        int torso_inc_skill_id = 0;
        int defence_skill_id = 0;
        // the largest defence a set can still gain from the Defense skill, which the search needs as an upper bound
        int max_defence_bonus = 0;
        // skill points needed and defence given, for every threshold of the Defense skill
        std::vector<std::pair<int, int>> defence_thresholds;
        // the two thresholds closest to zero, one per side, so that the shortcut below reads the data
        // and does not assume where the thresholds sit. The sides are kept apart because they can differ
        int smallest_positive_threshold = std::numeric_limits<int>::max();
        int largest_negative_threshold = std::numeric_limits<int>::min();
        std::shared_ptr<std::map<int, data_structures::skill_with_thresholds>> all_skills_with_thresholds;

    public:
        explicit stat_altering_skills(const std::map<int, data_structures::skill_with_thresholds>& all_skills_with_thresholds_arg)
            : all_skills_with_thresholds(std::make_shared<std::map<int, data_structures::skill_with_thresholds>>(all_skills_with_thresholds_arg)) {
            // find the two skills the code has to know by name
            for (const auto& [skill_id, skill] : *all_skills_with_thresholds) {
                if (skill.get_name() == data_structures::skill_names::TORSO_INC) {
                    torso_inc_skill_id = skill_id;
                }
                else if (skill.get_name() == data_structures::skill_names::DEFENCE) {
                    defence_skill_id = skill_id;
                    read_defence_bonus(skill);
                }
            }
            // without it the whole torso inc logic would be silently disabled
            if (torso_inc_skill_id == 0) {
                throw std::runtime_error("Skill 'Torso Inc' not found in the database.");
            }
            // without it every set would be ranked by the defence of its pieces alone
            if (defence_skill_id == 0) {
                throw std::runtime_error("Skill '" + data_structures::skill_names::DEFENCE + "' not found in the database.");
            }
            check_resistance_skills();
        }

        [[nodiscard]] int get_torso_inc_skill_id() const {
            return torso_inc_skill_id;
        }

        [[nodiscard]] int get_defence_skill_id() const {
            return defence_skill_id;
        }

        [[nodiscard]] int get_max_defence_bonus() const {
            return max_defence_bonus;
        }

        /**
         * the defence these skill points of the Defense skill give, by the strictest threshold they reach
         * this is the same rule armor_set::finalize applies, and it never falls when the points rise,
         * so feeding it an upper bound of the points gives an upper bound of the defence
         */
        [[nodiscard]] int defence_effect_for_points(const int points) const {
            // nothing is reachable below the threshold closest to zero on the side the points are on
            if (points >= 0 ? points < smallest_positive_threshold : points > largest_negative_threshold) {
                return 0;
            }
            int strictest_value = 0;
            int effect = 0;
            for (const auto& [value, threshold_effect] : defence_thresholds) {
                if ((points < 0 && value > 0) || (points > 0 && value < 0)) {
                    continue;
                }
                if ((points < 0 && points <= value) || (points > 0 && points >= value)) {
                    if (std::abs(value) > std::abs(strictest_value)) {
                        strictest_value = value;
                        effect = threshold_effect;
                    }
                }
            }
            return effect;
        }

        [[nodiscard]] const std::shared_ptr<std::map<int, data_structures::skill_with_thresholds>>& get_all_skills_with_thresholds() const {
            return all_skills_with_thresholds;
        }

    private:
        // finalize reads their amounts from the threshold names, a missing or unreadable one would silently drop a bonus
        void check_resistance_skills() const {
            namespace names = data_structures::skill_names;
            for (const std::string& name : {names::ALL_RESIST, names::FIRE_RES, names::WATER_RES, names::THUNDER_RES, names::ICE_RES, names::DRAGON_RES}) {
                const auto skill = std::ranges::find_if(*all_skills_with_thresholds, [&name](const auto& entry) { return entry.second.get_name() == name; });
                if (skill == all_skills_with_thresholds->end()) {
                    throw std::runtime_error("Skill '" + name + "' not found in the database.");
                }
                for (const data_structures::skill_threshold& threshold : *skill->second.get_skill_thresholds()) {
                    if (!util::string_tools::trailing_signed_number(threshold.get_name()).has_value()) {
                        throw std::runtime_error("Threshold '" + threshold.get_name() + "' of skill '" + name + "' does not end in a signed number.");
                    }
                }
            }
        }

        // the database holds the amount only in the name, so every threshold of this skill has to be readable
        void read_defence_bonus(const data_structures::skill_with_thresholds& defence_skill) {
            for (const data_structures::skill_threshold& threshold : *defence_skill.get_skill_thresholds()) {
                const std::optional<int> effect = util::string_tools::trailing_signed_number(threshold.get_name());
                if (!effect.has_value()) {
                    throw std::runtime_error("Threshold '" + threshold.get_name() + "' of skill '" + data_structures::skill_names::DEFENCE + "' does not end in a signed number.");
                }
                defence_thresholds.emplace_back(threshold.get_value(), effect.value());
                max_defence_bonus = std::max(max_defence_bonus, effect.value());
                // a threshold at zero is no level and would make the shortcut let everything through
                if (threshold.get_value() > 0) {
                    smallest_positive_threshold = std::min(smallest_positive_threshold, threshold.get_value());
                }
                else if (threshold.get_value() < 0) {
                    largest_negative_threshold = std::max(largest_negative_threshold, threshold.get_value());
                }
            }
        }
    };
}


#endif //MHFU_SET_SEARCH_STAT_ALTERING_SKILLS_H
