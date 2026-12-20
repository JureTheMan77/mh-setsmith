//
// every way to get an armor piece and to upgrade it, and what a set of them costs
//

#ifndef MHFU_SET_SEARCH_ARMOR_COSTS_H
#define MHFU_SET_SEARCH_ARMOR_COSTS_H

#include <map>
#include <set>
#include <tuple>
#include <vector>

#include "armor_price.h"
#include "armor_set_cost.h"
#include "armor_upgrade.h"
#include "armor_upgrade_step.h"
#include "material_amount.h"
#include "piece_choice.h"
#include "piece_cost.h"
#include "step_kind.h"

namespace data_structures {
    class armor_costs {
    private:
        //// these fields cannot be changed
        std::map<int, armor_price> prices; // by piece id
        // (piece id, forge or ticket, variant) to the materials of that recipe
        std::map<std::tuple<int, step_kind, int>, std::vector<material_amount>> recipes;
        // by piece id, ordered by level
        std::map<int, std::vector<armor_upgrade_step>> upgrades;
        std::set<int> felyne_pieces;
        ////

        [[nodiscard]] const armor_price& price_of(int piece_id) const;

    public:
        armor_costs(std::vector<armor_price> prices, std::map<std::tuple<int, step_kind, int>, std::vector<material_amount>> recipes,
                    std::map<int, std::vector<armor_upgrade_step>> upgrades, std::set<int> felyne_pieces);

        [[nodiscard]] bool knows(int piece_id) const;

        // forge recipes by variant, then ticket recipes by variant, then the Felyne, owned is always possible and not listed
        [[nodiscard]] std::vector<piece_choice> ways_to_get(int piece_id) const;

        // the smithy charges half the stored price, the Felyne all of it
        [[nodiscard]] piece_cost cost_of(const piece_choice& choice) const;

        // the steps above from_level, the extended ones only when asked
        [[nodiscard]] armor_upgrade upgrade_of(int piece_id, int from_level, bool extended) const;

        [[nodiscard]] armor_set_cost cost(const std::vector<piece_choice>& choices) const;
    };
} // data_structures

#endif //MHFU_SET_SEARCH_ARMOR_COSTS_H
