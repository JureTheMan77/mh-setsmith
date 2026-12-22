//
// the pure rules of the search, free of database and threading, so that they can be tested on their own
//

#include "search_rules.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <stdexcept>
#include <utility>

namespace search_logic {
    bool is_threshold_reached(const int points, const int threshold_value) {
        return threshold_value >= 0 ? points >= threshold_value : points <= threshold_value;
    }

    bool has_space_for_decoration_of_size(const int decoration_size, const int free_1_slots, const int free_2_slots, const int free_3_slots) {
        switch (decoration_size) {
        case 1:
            return free_1_slots > 0 || free_2_slots > 0 || free_3_slots > 0;
        case 2:
            return free_2_slots > 0 || free_3_slots > 0;
        case 3:
            return free_3_slots > 0;
        default:
            return false;
        }
    }

    void consume_decoration_slot(const int decoration_size, int& free_1_slots, int& free_2_slots, int& free_3_slots) {
        switch (decoration_size) {
        case 1:
            if (free_1_slots > 0) {
                // mark 1_slot as used
                free_1_slots -= 1;
            }
            else if (free_2_slots > 0) {
                // mark 2_slot as used, add another 1_slot
                free_2_slots -= 1;
                free_1_slots += 1;
            }
            else {
                // mark 3_slot as used, add another 2_slot
                free_3_slots -= 1;
                free_2_slots += 1;
            }
            break;
        case 2:
            if (free_2_slots > 0) {
                // mark 2_slot as used
                free_2_slots -= 1;
            }
            else {
                // mark 3_slot as used, add another 1_slot
                free_3_slots -= 1;
                free_1_slots += 1;
            }
            break;
        case 3:
            // mark 3_slot as used
            free_3_slots -= 1;
            break;
        default: ;
        }
    }

    std::string combination_key(const std::vector<std::uint8_t>& equipped_counts, const std::vector<std::uint8_t>& plate_counts) {
        // every count in place, so the key is unique only while both vectors have the same length
        if (equipped_counts.size() != plate_counts.size()) {
            throw std::invalid_argument("combination_key needs counts of the same decoration table");
        }
        std::string key;
        key.reserve(equipped_counts.size() + plate_counts.size());
        key.append_range(equipped_counts);
        key.append_range(plate_counts);
        return key;
    }

    std::vector<data_structures::skill_threshold> strictest_threshold_per_skill(const std::vector<data_structures::skill_threshold>& skill_thresholds) {
        std::map<int, data_structures::skill_threshold> strictest;
        for (const data_structures::skill_threshold& skill_threshold : skill_thresholds) {
            const auto known = strictest.find(skill_threshold.get_skill_id());
            if (known == strictest.end()) {
                strictest.emplace(skill_threshold.get_skill_id(), skill_threshold);
            }
            // on equal strength the positive one wins, so the input order does not matter
            else if (std::abs(skill_threshold.get_value()) > std::abs(known->second.get_value()) ||
                (std::abs(skill_threshold.get_value()) == std::abs(known->second.get_value()) && skill_threshold.get_value() > known->second.get_value())) {
                known->second = skill_threshold;
            }
        }

        std::vector<data_structures::skill_threshold> result;
        result.reserve(strictest.size());
        for (const auto& [skill_id, skill_threshold] : strictest) {
            result.push_back(skill_threshold);
        }
        return result;
    }

    bool fits_sex(const data_structures::armor_piece_record& record, const hunter_sex sex) {
        return sex == hunter_sex::male ? record.is_male() : record.is_female();
    }

    bool is_armor_candidate(const data_structures::armor_piece_record& record, const data_structures::armor_piece_type type, const hunter_class hunter, const hunter_sex sex) {
        const data_structures::armor_piece& piece = *record.get_piece();
        return piece.get_type() == type
            && (hunter == hunter_class::blademaster ? record.is_blademaster() : record.is_gunner())
            && fits_sex(record, sex);
    }

    bool is_decoration_candidate(const data_structures::decoration& jewel, const std::vector<data_structures::skill_threshold>& thresholds) {
        return std::ranges::any_of(jewel.get_skills_with_points(), [&](const auto& skill) {
            return std::ranges::any_of(thresholds, [&](const data_structures::skill_threshold& threshold) {
                return threshold.get_skill_id() == skill.first
                    && ((skill.second > 0 && threshold.get_value() > 0) || (skill.second < 0 && threshold.get_value() < 0));
            });
        });
    }

    void reject_both_signs(const data_structures::game_data& data, const std::vector<std::string>& names) {
        const std::vector<std::string> conflicting = data.conflicting_threshold_names(names);
        if (conflicting.empty()) {
            return;
        }
        std::string message = "Both a positive and a negative threshold of:";
        for (const std::string& name : conflicting) {
            message += "\n  " + name;
        }
        throw std::invalid_argument(message);
    }

    std::vector<std::shared_ptr<const data_structures::armor_piece>> armor_candidates(const data_structures::game_data& data, const data_structures::armor_piece_type type,
                                                                                const hunter_class hunter, const hunter_sex sex) {
        std::vector<std::shared_ptr<const data_structures::armor_piece>> out;
        for (const data_structures::armor_piece_record& record : data.get_armor_pieces()) {
            if (is_armor_candidate(record, type, hunter, sex)) {
                out.push_back(record.get_piece());
            }
        }
        std::ranges::sort(out, [](const auto& left, const auto& right) {
            if (left->get_defence() != right->get_defence()) {
                return left->get_defence() > right->get_defence();
            }
            return left->get_id() < right->get_id();
        });
        return out;
    }

    std::map<int, double> best_points_per_slot(const std::map<int, data_structures::decoration>& decorations) {
        // skill_id, best points per slot
        std::map<int, double> points_per_slot_per_skill;
        for (const auto& [decoration_id, decoration] : decorations) {
            for (const auto& [skill_id, points] : decoration.get_skills_with_points()) {
                if (points < 0) {
                    continue;
                }
                const double points_per_slot = points / static_cast<double>(decoration.get_slot_size());
                if (!points_per_slot_per_skill.contains(skill_id)) {
                    points_per_slot_per_skill.emplace(skill_id, points_per_slot);
                }
                else if (points_per_slot_per_skill.at(skill_id) < points_per_slot) {
                    points_per_slot_per_skill.at(skill_id) = points_per_slot;
                }
            }
        }
        return points_per_slot_per_skill;
    }

    std::map<int, double> best_negative_points_per_slot(const std::map<int, data_structures::decoration>& decorations) {
        std::map<int, double> per_slot;
        for (const auto& [decoration_id, decoration] : decorations) {
            for (const auto& [skill_id, points] : decoration.get_skills_with_points()) {
                if (points >= 0) {
                    continue;
                }
                const double taken = -points / static_cast<double>(decoration.get_slot_size());
                const auto found = per_slot.find(skill_id);
                if (found == per_slot.end() || found->second < taken) {
                    per_slot.insert_or_assign(skill_id, taken);
                }
            }
        }
        return per_slot;
    }

    piece_profile profile_of(const data_structures::armor_piece& piece, const std::vector<data_structures::skill_threshold>& desired_skill_thresholds, const int torso_inc_skill_id,
                             const std::vector<int>& ranking_skill_ids) {
        std::vector<int> wanted_points;
        wanted_points.reserve(desired_skill_thresholds.size());
        for (const data_structures::skill_threshold& threshold : desired_skill_thresholds) {
            wanted_points.push_back(piece.get_skill_points_of_skill(threshold.get_skill_id()));
        }
        std::vector<int> ranking_points;
        ranking_points.reserve(ranking_skill_ids.size());
        for (const int skill_id : ranking_skill_ids) {
            ranking_points.push_back(piece.get_skill_points_of_skill(skill_id));
        }
        return {std::move(wanted_points), piece.get_decoration_slots(), piece.has_torso_inc(torso_inc_skill_id) != 0, std::move(ranking_points)};
    }

    std::vector<piece_group> group_by_profile(const std::vector<std::shared_ptr<const data_structures::armor_piece>>& candidates,
                                              const std::vector<data_structures::skill_threshold>& desired_skill_thresholds, const int torso_inc_skill_id,
                                              const std::vector<int>& ranking_skill_ids) {
        // profiles in the order they first appear, each with the members in the order of the candidates
        std::vector<std::pair<piece_profile, std::vector<std::shared_ptr<const data_structures::armor_piece>>>> found;
        std::map<piece_profile, size_t> index_of;
        for (const auto& piece : candidates) {
            piece_profile profile = profile_of(*piece, desired_skill_thresholds, torso_inc_skill_id, ranking_skill_ids);
            const auto known = index_of.find(profile);
            if (known == index_of.end()) {
                index_of.emplace(profile, found.size());
                found.emplace_back(std::move(profile), std::vector{piece});
            }
            else {
                found.at(known->second).second.push_back(piece);
            }
        }
        std::vector<piece_group> groups;
        groups.reserve(found.size());
        for (auto& [profile, members] : found) {
            groups.emplace_back(std::move(profile), std::move(members));
        }
        return groups;
    }
} // search_logic
