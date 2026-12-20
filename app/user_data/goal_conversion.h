//
// From a card's set and choices to a goal by name and back, against whatever game data is current.
//

#ifndef MHFU_APP_GOAL_CONVERSION_H
#define MHFU_APP_GOAL_CONVERSION_H

#include <string>
#include <vector>

#include "data_structures/armor_set.h"
#include "data_structures/decoration_costs.h"
#include "data_structures/game_data.h"
#include "data_structures/skill_threshold.h"
#include "data_structures/weapon_tree.h"
#include "goal_content.h"
#include "goal_set.h"
#include "named_choices.h"
#include "named_row_way.h"
#include "resolved_goal.h"
#include "user_data/cost_choices.h"
#include "user_data/cost_row_kind.h"
#include "user_data/cost_way.h"

namespace user_data {
    // the row and the way by name; the piece is one of the set's
    [[nodiscard]] named_row_way name_way(cost_row_kind kind, int id, const cost_way& way, const data_structures::armor_set& set,
                                         const data_structures::decoration_costs& decorations, const data_structures::weapon_tree& weapons);

    [[nodiscard]] named_choices named_choices_of(const cost_choices& choices, const data_structures::armor_set& set, const data_structures::decoration_costs& decorations,
                                                 const data_structures::weapon_tree& weapons);

    // only what the set and the game data still know, the rest is left out without a word
    [[nodiscard]] cost_choices choices_of(const named_choices& named, const data_structures::armor_set& set, const data_structures::decoration_costs& decorations,
                                          const data_structures::weapon_tree& weapons);

    // the desired skills, without them the positive reached ones, without both "Set"
    [[nodiscard]] std::string goal_name(const std::vector<std::string>& desired, const std::vector<data_structures::skill_threshold>& reached);

    // weapon_name is empty for a set without a weapon
    [[nodiscard]] goal_content goal_content_of(const data_structures::armor_set& set, bool blademaster, bool male, const std::string& weapon_name,
                                               const std::vector<std::string>& desired, const cost_choices& choices, const data_structures::game_data& data,
                                               const data_structures::decoration_costs& decorations, const data_structures::weapon_tree& weapons);

    // never throws for a missing name, it is listed instead
    [[nodiscard]] resolved_goal resolve_goal(const goal_set& goal, const data_structures::game_data& data, const data_structures::weapon_tree& weapons,
                                             const data_structures::decoration_costs& decorations);
} // user_data

#endif //MHFU_APP_GOAL_CONVERSION_H
