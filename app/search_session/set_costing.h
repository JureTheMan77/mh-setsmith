//
// What a found set still costs the hunter, by the cheapest ways unless the player chose others.
//

#ifndef MHFU_APP_SET_COSTING_H
#define MHFU_APP_SET_COSTING_H

#include <expected>
#include <optional>

#include "cost_gap.h"
#include "user_data/cost_choices.h"
#include "data_structures/armor_costs.h"
#include "data_structures/armor_set.h"
#include "data_structures/bowgun_state.h"
#include "data_structures/decoration_costs.h"
#include "data_structures/weapon_tree.h"
#include "set_cost.h"
#include "user_data/owned_list.h"

namespace user_data {
    // a gap instead of a cost when the tables do not know a piece, decoration or weapon of the set, or the hunter's copy is in a state the game never makes
    [[nodiscard]] std::expected<set_cost, cost_gap> cost_of_set(const data_structures::armor_set& set, std::optional<int> weapon_id, const owned_list& owned, const cost_choices& choices,
                                                                const data_structures::armor_costs& armor, const data_structures::weapon_tree& weapons,
                                                                const data_structures::decoration_costs& decorations);

    // the state the refit of the bowgun leads to: the target of the player, without one or out of reach the top with the attachments the hunter has;
    // as the game hands it out for every other weapon
    [[nodiscard]] data_structures::bowgun_state bowgun_goal(const data_structures::weapon& weapon, const owned_list& owned, const cost_choices& choices);

    // with what the hunter has of each
    [[nodiscard]] std::vector<material_need> needs_of(const std::vector<data_structures::material_amount>& materials, const owned_list& owned);
} // user_data

#endif //MHFU_APP_SET_COSTING_H
