//
// the recipes of every decoration with their amounts, and what the smithy charges to make one
//

#ifndef MHFU_SET_SEARCH_DECORATION_COSTS_H
#define MHFU_SET_SEARCH_DECORATION_COSTS_H

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "material_amount.h"

namespace data_structures {
    class decoration_costs {
    private:
        //// these fields cannot be changed
        std::map<int, std::string> names;
        std::map<int, std::uint32_t> prices; // the item price, only for decorations that have one
        std::map<std::pair<int, int>, std::vector<material_amount>> recipes; // (decoration id, variant)
        ////

        [[nodiscard]] const std::string& checked_name(int decoration_id) const;

    public:
        decoration_costs(std::map<int, std::string> names, std::map<int, std::uint32_t> prices, std::map<std::pair<int, int>, std::vector<material_amount>> recipes);

        [[nodiscard]] bool knows(int decoration_id) const;

        [[nodiscard]] const std::string& name_of(int decoration_id) const;

        // ascending, empty for a decoration without a recipe
        [[nodiscard]] std::vector<int> variants_of(int decoration_id) const;

        [[nodiscard]] const std::vector<material_amount>& recipe(int decoration_id, int variant) const;

        // for one decoration: half the item price, at least 1 (FUN_09aa4058), nothing without a price
        [[nodiscard]] std::optional<std::uint32_t> price_of(int decoration_id, int variant) const;
    };
} // data_structures

#endif //MHFU_SET_SEARCH_DECORATION_COSTS_H
