#include "game_data.h"

#include <algorithm>
#include <set>
#include <utility>

#include "common/string_tools.h"

namespace data_structures {
    namespace {
        std::set<std::string> folded(const std::vector<std::string>& names) {
            std::set<std::string> out;
            for (const std::string& name : names) {
                out.insert(util::string_tools::fold_case(name));
            }
            return out;
        }

        // the names not among the known ones, in the given order
        std::vector<std::string> unknown_names(const std::set<std::string>& known, const std::vector<std::string>& names) {
            std::vector<std::string> unknown;
            for (const std::string& name : names) {
                if (!known.contains(util::string_tools::fold_case(name))) {
                    unknown.push_back(name);
                }
            }
            return unknown;
        }
    }

    game_data::game_data(std::vector<armor_piece_record> armor_pieces, std::vector<decoration> decorations, std::map<int, skill_with_thresholds> skills)
        : armor_pieces(std::move(armor_pieces)), decorations(std::move(decorations)), skills(std::move(skills)) {
        for (const auto& [id, skill] : this->skills) {
            for (const skill_threshold& threshold : *skill.get_skill_thresholds()) {
                thresholds.push_back(threshold);
            }
        }
        std::ranges::sort(thresholds, {}, &skill_threshold::get_threshold_id);
    }

    std::vector<std::string> game_data::unknown_threshold_names(const std::vector<std::string>& names) const {
        std::set<std::string> known;
        for (const skill_threshold& threshold : thresholds) {
            known.insert(util::string_tools::fold_case(threshold.get_name()));
        }
        return unknown_names(known, names);
    }

    std::vector<std::string> game_data::conflicting_threshold_names(const std::vector<std::string>& names) const {
        std::set<int> positive;
        std::set<int> negative;
        for (const skill_threshold& threshold : thresholds_of_names(names)) {
            (threshold.get_value() > 0 ? positive : negative).insert(threshold.get_skill_id());
        }
        std::vector<std::string> out;
        for (const auto& [id, skill] : skills) {
            if (positive.contains(id) && negative.contains(id)) {
                out.push_back(skill.get_name());
            }
        }
        return out;
    }

    std::vector<std::string> game_data::unknown_piece_names(const std::vector<std::string>& names) const {
        std::set<std::string> known;
        for (const armor_piece_record& record : armor_pieces) {
            known.insert(util::string_tools::fold_case(record.get_piece()->get_name()));
        }
        return unknown_names(known, names);
    }

    std::vector<std::string> game_data::unknown_decoration_names(const std::vector<std::string>& names) const {
        std::set<std::string> known;
        for (const decoration& record : decorations) {
            known.insert(util::string_tools::fold_case(record.get_name()));
        }
        return unknown_names(known, names);
    }

    std::vector<skill_threshold> game_data::thresholds_of_names(const std::vector<std::string>& names) const {
        const std::set<std::string> wanted = folded(names);
        std::vector<skill_threshold> out;
        for (const skill_threshold& threshold : thresholds) {
            if (wanted.contains(util::string_tools::fold_case(threshold.get_name()))) {
                out.push_back(threshold);
            }
        }
        return out;
    }

    std::vector<std::string> game_data::positive_thresholds_except(const std::vector<std::string>& names) const {
        const std::set<std::string> excluded = folded(names);
        std::vector<std::string> out;
        for (const skill_threshold& threshold : thresholds) {
            if (threshold.get_value() > 0 && !excluded.contains(util::string_tools::fold_case(threshold.get_name()))) {
                out.push_back(threshold.get_name());
            }
        }
        return out;
    }

    std::vector<std::string> game_data::extra_candidates(const std::vector<std::string>& chosen, const std::vector<std::string>& in_groups) const {
        // the highest value of each skill
        const auto highest = [this](const std::vector<std::string>& names) {
            std::map<int, int> values;
            for (const skill_threshold& threshold : thresholds_of_names(names)) {
                const auto [it, inserted] = values.try_emplace(threshold.get_skill_id(), threshold.get_value());
                if (!inserted) {
                    it->second = std::max(it->second, threshold.get_value());
                }
            }
            return values;
        };
        const std::map<int, int> chosen_value = highest(chosen);
        const std::map<int, int> group_value = highest(in_groups);
        std::vector<std::string> out;
        for (const skill_threshold& threshold : thresholds) {
            const auto it = chosen_value.find(threshold.get_skill_id());
            const auto in_group = group_value.find(threshold.get_skill_id());
            // a chosen negative threshold of the skill rules out its positive ones
            if (threshold.get_value() > 0 && (it == chosen_value.end() || (it->second > 0 && threshold.get_value() > it->second))
                && (in_group == group_value.end() || threshold.get_value() >= in_group->second)) {
                out.push_back(threshold.get_name());
            }
        }
        return out;
    }
} // data_structures
