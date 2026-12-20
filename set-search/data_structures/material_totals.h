//
// the materials of several steps added up per item
//

#ifndef MHFU_SET_SEARCH_MATERIAL_TOTALS_H
#define MHFU_SET_SEARCH_MATERIAL_TOTALS_H

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "material_amount.h"

namespace data_structures {
    // one entry per item, ordered by item id
    [[nodiscard]] inline std::vector<material_amount> material_totals(const std::vector<std::vector<material_amount>>& lists) {
        std::map<int, std::pair<std::string, int>> by_item;
        for (const std::vector<material_amount>& list : lists) {
            for (const material_amount& material : list) {
                auto& [name, amount] = by_item[material.get_item_id()];
                name = material.get_item_name();
                amount += material.get_amount();
            }
        }
        std::vector<material_amount> total;
        for (const auto& [item_id, named] : by_item) {
            total.emplace_back(item_id, named.first, named.second);
        }
        return total;
    }
} // data_structures

#endif //MHFU_SET_SEARCH_MATERIAL_TOTALS_H
