//
// Created by jure on 21. 02. 26.
//

#include "armor_set.h"

#include <algorithm>
#include <cstdlib>
#include <format>
#include <iterator>
#include <optional>
#include <stdexcept>

#include "skill_names.h"
#include "skill_with_thresholds.h"
#include "common/string_tools.h"

namespace {
    // the database keeps the amount of a stat altering threshold only in its name, "Defense +20" is 20 more defence
    int amount_in_name(const std::string& threshold_name, const std::string& skill_name) {
        const std::optional<int> effect = util::string_tools::trailing_signed_number(threshold_name);
        // a name that cannot be read would silently drop what this skill gives
        if (!effect.has_value()) {
            throw std::runtime_error("Threshold '" + threshold_name + "' of skill '" + skill_name + "' does not end in a signed number.");
        }
        return effect.value();
    }

    // one stat line, with the breakdown only when a skill changes it
    void append_stat(std::string& result, const std::string& label, const int pieces, const int from_skills) {
        std::format_to(std::back_inserter(result), "{}: {}", label, pieces + from_skills);
        if (from_skills != 0) {
            std::format_to(std::back_inserter(result), " (pieces {}, skill {:+})", pieces, from_skills);
        }
        result.append("\n");
    }

    // the case is ignored, which is what a person means by alphabetical and what the collation of the database does
    bool name_precedes(const std::string& left, const std::string& right) {
        const std::string lower_left = util::string_tools::to_lower_ascii(left);
        const std::string lower_right = util::string_tools::to_lower_ascii(right);
        if (lower_left != lower_right) {
            return lower_left < lower_right;
        }
        // two names that differ only in case still need one order
        return left < right;
    }

    /**
     * the decorations of a set are held in a map keyed by decoration id, so an alphabetical list has to
     * be built from the names, and the id keeps the order total in case two of them share a name
     */
    std::vector<int> decoration_ids_by_name(const std::map<int, int>& decorations, const std::map<int, data_structures::decoration>& decoration_lookup) {
        std::vector<int> ids;
        ids.reserve(decorations.size());
        for (const auto& [decoration_id, amount] : decorations) {
            ids.push_back(decoration_id);
        }
        std::sort(ids.begin(), ids.end(), [&decoration_lookup](const int left, const int right) {
            const std::string& left_name = decoration_lookup.at(left).get_name();
            const std::string& right_name = decoration_lookup.at(right).get_name();
            if (left_name != right_name) {
                return name_precedes(left_name, right_name);
            }
            return left < right;
        });
        return ids;
    }
}

namespace data_structures {
    void armor_set::calculate_cached_values(const int torso_inc_skill_id) {
        // torso inc must be known before the free slots are counted
        torso_inc_factor = 1 + helmet->has_torso_inc(torso_inc_skill_id) + plate->has_torso_inc(torso_inc_skill_id) + gauntlets->has_torso_inc(torso_inc_skill_id) +
            waist->has_torso_inc(torso_inc_skill_id) + leggings->has_torso_inc(torso_inc_skill_id);
        calculate_free_decoration_slots();
        sum_defence = helmet->get_defence() + plate->get_defence() + gauntlets->get_defence() + waist->get_defence() + leggings->get_defence();
        sum_fire_resistance = helmet->get_fire_resistance() + plate->get_fire_resistance() + gauntlets->get_fire_resistance() + waist->get_fire_resistance() + leggings->get_fire_resistance();
        sum_thunder_resistance = helmet->get_thunder_resistance() + plate->get_thunder_resistance() + gauntlets->get_thunder_resistance() + waist->get_thunder_resistance() + leggings->
            get_thunder_resistance();
        sum_dragon_resistance = helmet->get_dragon_resistance() + plate->get_dragon_resistance() + gauntlets->get_dragon_resistance() + waist->get_dragon_resistance() + leggings->
            get_dragon_resistance();
        sum_water_resistance = helmet->get_water_resistance() + plate->get_water_resistance() + gauntlets->get_water_resistance() + waist->get_water_resistance() + leggings->get_water_resistance();
        sum_ice_resistance = helmet->get_ice_resistance() + plate->get_ice_resistance() + gauntlets->get_ice_resistance() + waist->get_ice_resistance() + leggings->get_ice_resistance();
    }

    void armor_set::calculate_free_decoration_slots() {
        free_1_slots = 0;
        free_2_slots = 0;
        free_3_slots = 0;
        free_plate_slots = 0;
        increment_free_slots(helmet->get_decoration_slots());
        // track plate slots separately in case of torso inc
        if (has_torso_inc()) {
            free_plate_slots = plate->get_decoration_slots();
        }
        else {
            increment_free_slots(plate->get_decoration_slots());
        }
        increment_free_slots(gauntlets->get_decoration_slots());
        increment_free_slots(waist->get_decoration_slots());
        increment_free_slots(leggings->get_decoration_slots());
        increment_free_slots(weapon_decoration_slots);
    }

    void armor_set::increment_free_slots(const int free_size) {
        switch (free_size) {
        case 1:
            free_1_slots += 1;
            break;
        case 2:
            free_2_slots += 1;
            break;
        case 3:
            free_3_slots += 1;
            break;
        default: ;
        }
    }

    void armor_set::add_sum_skill_points(const int skill_id, const int skill_points) {
        if (!sum_skill_points.contains(skill_id)) {
            sum_skill_points.emplace(skill_id, skill_points);
        }
        else {
            sum_skill_points.at(skill_id) += skill_points;
        }
    }

    int armor_set::sum_skill_points_of_skill(const int skill_id) const {
        return helmet->get_skill_points_of_skill(skill_id) + plate->get_skill_points_of_skill(skill_id) * torso_inc_factor + gauntlets->get_skill_points_of_skill(skill_id) +
            waist->get_skill_points_of_skill(skill_id) + leggings->get_skill_points_of_skill(skill_id);
    }

    /**
     * in case of torso inc, this checks non-plate armor pieces
     */
    bool armor_set::has_space_for_any_decoration() const {
        return free_1_slots > 0 || free_2_slots > 0 || free_3_slots > 0;
    }

    void armor_set::calculate_skill_points(const std::map<int, decoration>& decoration_lookup) {
        // repeated calls must not accumulate
        sum_skill_points.clear();
        // sum all skill points
        for (const auto& [skill_id, points] : helmet->get_skills_with_points()) {
            add_sum_skill_points(skill_id, points);
        }
        for (const auto& [skill_id, points] : plate->get_skills_with_points()) {
            // also take torso inc into account
            add_sum_skill_points(skill_id, points * torso_inc_factor);
        }
        for (const auto& [skill_id, points] : gauntlets->get_skills_with_points()) {
            add_sum_skill_points(skill_id, points);
        }
        for (const auto& [skill_id, points] : waist->get_skills_with_points()) {
            add_sum_skill_points(skill_id, points);
        }
        for (const auto& [skill_id, points] : leggings->get_skills_with_points()) {
            add_sum_skill_points(skill_id, points);
        }
        for (const auto& [decoration_id, amount] : equipped_decorations) {
            for (const auto& [skill_id, points] : decoration_lookup.at(decoration_id).get_skills_with_points()) {
                add_sum_skill_points(skill_id, points * amount);
            }
        }
        for (const auto& [decoration_id, amount] : plate_decorations) {
            for (const auto& [skill_id, points] : decoration_lookup.at(decoration_id).get_skills_with_points()) {
                // also take torso inc into account
                add_sum_skill_points(skill_id, points * amount * torso_inc_factor);
            }
        }
    }


    void armor_set::finalize(const std::map<int, skill_with_thresholds>& all_skills_with_thresholds, const std::map<int, decoration>& decoration_lookup) {
        calculate_skill_points(decoration_lookup);
        reached_thresholds.clear();
        defence_from_skills = 0;
        fire_resistance_from_skills = 0;
        thunder_resistance_from_skills = 0;
        dragon_resistance_from_skills = 0;
        water_resistance_from_skills = 0;
        ice_resistance_from_skills = 0;

        // which thresholds are reached? the game fills its six slots tree by tree in the order of the skill ids
        int used_slots = 0;
        for (const auto& [skill_id, points] : sum_skill_points) {
            if (used_slots == max_active_skills) {
                break;
            }
            // a tree of ten points without a threshold on that side still takes a slot
            const bool takes_slot = points >= 10 || points <= -10;
            const auto skill_info = all_skills_with_thresholds.find(skill_id);
            if (skill_info == all_skills_with_thresholds.end() || skill_info->second.get_skill_thresholds()->empty()) {
                used_slots += takes_slot ? 1 : 0;
                continue;
            }
            const std::vector<skill_threshold>& thresholds = *skill_info->second.get_skill_thresholds();
            const skill_threshold* reached_threshold = nullptr;
            for (const skill_threshold& threshold : thresholds) {
                // a threshold at zero says the skill exists, not that a level is reached - that is Torso Inc
                if (threshold.get_value() == 0) {
                    continue;
                }
                if ((points < 0 && threshold.get_value() > 0) || (points > 0 && threshold.get_value() < 0)) {
                    continue;
                }
                if ((points < 0 && points <= threshold.get_value()) || (points > 0 && points >= threshold.get_value())) {
                    // enough skill points to reach this (possibly negative) threshold, keep the strictest one
                    if (reached_threshold == nullptr || std::abs(threshold.get_value()) > std::abs(reached_threshold->get_value())) {
                        reached_threshold = &threshold;
                    }
                }
            }
            if (reached_threshold == nullptr) {
                used_slots += takes_slot ? 1 : 0;
            }
            else {
                used_slots++;
                reached_thresholds.push_back(*reached_threshold);
                const std::string& skill_name = skill_info->second.get_name();
                if (skill_name == skill_names::DEFENCE) {
                    defence_from_skills += amount_in_name(reached_threshold->get_name(), skill_name);
                }
                else if (skill_name == skill_names::ALL_RESIST) {
                    const int amount = amount_in_name(reached_threshold->get_name(), skill_name);
                    fire_resistance_from_skills += amount;
                    thunder_resistance_from_skills += amount;
                    dragon_resistance_from_skills += amount;
                    water_resistance_from_skills += amount;
                    ice_resistance_from_skills += amount;
                }
                else if (skill_name == skill_names::FIRE_RES) {
                    fire_resistance_from_skills += amount_in_name(reached_threshold->get_name(), skill_name);
                }
                else if (skill_name == skill_names::THUNDER_RES) {
                    thunder_resistance_from_skills += amount_in_name(reached_threshold->get_name(), skill_name);
                }
                else if (skill_name == skill_names::DRAGON_RES) {
                    dragon_resistance_from_skills += amount_in_name(reached_threshold->get_name(), skill_name);
                }
                else if (skill_name == skill_names::WATER_RES) {
                    water_resistance_from_skills += amount_in_name(reached_threshold->get_name(), skill_name);
                }
                else if (skill_name == skill_names::ICE_RES) {
                    ice_resistance_from_skills += amount_in_name(reached_threshold->get_name(), skill_name);
                }
            }
        }
    }

    std::string armor_set::to_string(const std::map<int, decoration>& decoration_lookup) const {
        std::string result;
        // armor pieces
        result.append(helmet->get_name()).append("\n").append(plate->get_name()).append("\n").append(gauntlets->get_name()).append("\n").append(waist->get_name()).append("\n").
               append(leggings->get_name()).append("\n");

        // reached thresholds, alphabetically, because finalize fills them in the order of the skill ids
        result.append("---SKILLS--------").append("\n");
        std::vector<std::string> threshold_names;
        threshold_names.reserve(reached_thresholds.size());
        for (const skill_threshold& reached_threshold : reached_thresholds) {
            threshold_names.push_back(reached_threshold.get_name());
        }
        std::sort(threshold_names.begin(), threshold_names.end(), name_precedes);
        for (const std::string& name : threshold_names) {
            result.append(name).append("\n");
        }

        // stats
        result.append("---STATS---------").append("\n");
        // the equipment box in the game shows the pieces alone, the skills apply during a quest
        append_stat(result, "Defence", sum_defence, defence_from_skills);
        append_stat(result, "Fire resistance", sum_fire_resistance, fire_resistance_from_skills);
        append_stat(result, "Thunder resistance", sum_thunder_resistance, thunder_resistance_from_skills);
        append_stat(result, "Dragon resistance", sum_dragon_resistance, dragon_resistance_from_skills);
        append_stat(result, "Water resistance", sum_water_resistance, water_resistance_from_skills);
        append_stat(result, "Ice resistance", sum_ice_resistance, ice_resistance_from_skills);

        // torso inc
        if (has_torso_inc() && !plate_decorations.empty()) {
            result.append("---!TORSO INC!---").append("\n").append("Plate decorations:").append("\n");
            for (const int decoration_id : decoration_ids_by_name(plate_decorations, decoration_lookup)) {
                std::format_to(std::back_inserter(result), "{} {}\n", plate_decorations.at(decoration_id), decoration_lookup.at(decoration_id).get_name());
            }
            if (free_plate_slots > 0) {
                std::format_to(std::back_inserter(result), "Free plate slots: {}\n", free_plate_slots);
            }
        }

        // required decorations
        if (!equipped_decorations.empty()) {
            result.append("---DECORATIONS---").append("\n");
            for (const int decoration_id : decoration_ids_by_name(equipped_decorations, decoration_lookup)) {
                std::format_to(std::back_inserter(result), "{} {}\n", equipped_decorations.at(decoration_id), decoration_lookup.at(decoration_id).get_name());
            }
        }

        // free slots
        if (has_space_for_any_decoration()) {
            result.append("---FREE SLOTS----").append("\n");
            if (free_1_slots > 0) {
                std::format_to(std::back_inserter(result), "1 slot: {}\n", free_1_slots);
            }
            if (free_2_slots > 0) {
                std::format_to(std::back_inserter(result), "2 slot: {}\n", free_2_slots);
            }
            if (free_3_slots > 0) {
                std::format_to(std::back_inserter(result), "3 slot: {}\n", free_3_slots);
            }
        }
        return result;
    }
} // data_structures
