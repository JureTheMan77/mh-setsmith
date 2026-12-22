//
// the pure rules of the search, free of database and threading, so that they can be tested on their own
//

#ifndef MHFU_SET_SEARCH_SEARCH_RULES_H
#define MHFU_SET_SEARCH_SEARCH_RULES_H
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "../data_structures/armor_piece.h"
#include "../data_structures/armor_piece_record.h"
#include "../data_structures/armor_piece_type.h"
#include "../data_structures/armor_set.h"
#include "../data_structures/decoration.h"
#include "../data_structures/decoration.h"
#include "../data_structures/game_data.h"
#include "../data_structures/skill_threshold.h"
#include "hunter_class.h"
#include "hunter_sex.h"
#include "piece_group.h"
#include "piece_profile.h"

namespace search_logic {
    // a threshold with a negative value is reached from the other direction
    bool is_threshold_reached(int points, int threshold_value);

    bool has_space_for_decoration_of_size(int decoration_size, int free_1_slots, int free_2_slots, int free_3_slots);

    /**
     * uses up one slot of the given size, splitting a larger slot when needed
     * the caller must have checked has_space_for_decoration_of_size first
     */
    void consume_decoration_slot(int decoration_size, int& free_1_slots, int& free_2_slots, int& free_3_slots);

    // the equipped counts, then the plate counts, one byte each; both have one count per decoration of the same table, else it throws
    std::string combination_key(const std::vector<std::uint8_t>& equipped_counts, const std::vector<std::uint8_t>& plate_counts);

    // two thresholds of one skill share one entry in the search state, so only the strictest one may be kept
    std::vector<data_structures::skill_threshold> strictest_threshold_per_skill(const std::vector<data_structures::skill_threshold>& skill_thresholds);

    // the game gives a hunter only armor of their sex
    [[nodiscard]] bool fits_sex(const data_structures::armor_piece_record& record, hunter_sex sex);

    // a piece is a candidate when it is of the type and the hunter may wear it, its skills and slots do not matter
    bool is_armor_candidate(const data_structures::armor_piece_record& record, data_structures::armor_piece_type type, hunter_class hunter, hunter_sex sex);

    // a decoration is a candidate when it moves a threshold of its skill toward it: positive points a positive one, negative points a negative one
    bool is_decoration_candidate(const data_structures::decoration& jewel, const std::vector<data_structures::skill_threshold>& thresholds);

    // throws std::invalid_argument naming, one per line, the skills with both a positive and a negative threshold among the names
    void reject_both_signs(const data_structures::game_data& data, const std::vector<std::string>& names);

    // the candidates of one type, by defence from the highest, by id on equal defence
    std::vector<std::shared_ptr<const data_structures::armor_piece>> armor_candidates(const data_structures::game_data& data, data_structures::armor_piece_type type, hunter_class hunter,
                                                                                hunter_sex sex);

    // per skill, the most points a decoration gives per slot it takes, penalties left out
    std::map<int, double> best_points_per_slot(const std::map<int, data_structures::decoration>& decorations);

    // per skill the most points one slot can take away, as a positive number
    std::map<int, double> best_negative_points_per_slot(const std::map<int, data_structures::decoration>& decorations);

    piece_profile profile_of(const data_structures::armor_piece& piece, const std::vector<data_structures::skill_threshold>& desired_skill_thresholds, int torso_inc_skill_id,
                             const std::vector<int>& ranking_skill_ids);

    // groups in the order of their first member, so by best defence when the candidates come from armor_candidates
    std::vector<piece_group> group_by_profile(const std::vector<std::shared_ptr<const data_structures::armor_piece>>& candidates,
                                              const std::vector<data_structures::skill_threshold>& desired_skill_thresholds, int torso_inc_skill_id,
                                              const std::vector<int>& ranking_skill_ids);
} // search_logic

#endif //MHFU_SET_SEARCH_SEARCH_RULES_H
