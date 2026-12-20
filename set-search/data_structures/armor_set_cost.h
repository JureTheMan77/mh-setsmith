//
// what the pieces of a set cost together
//

#ifndef MHFU_SET_SEARCH_ARMOR_SET_COST_H
#define MHFU_SET_SEARCH_ARMOR_SET_COST_H

#include <cstdint>
#include <utility>
#include <vector>

#include "material_amount.h"
#include "material_totals.h"
#include "piece_cost.h"

namespace data_structures {
    class armor_set_cost {
    private:
        //// these fields cannot be changed
        std::vector<piece_cost> pieces;
        ////

    public:
        explicit armor_set_cost(std::vector<piece_cost> pieces)
            : pieces(std::move(pieces)) {
        }

        [[nodiscard]] const std::vector<piece_cost>& get_pieces() const {
            return pieces;
        }

        [[nodiscard]] std::uint64_t get_total_price() const {
            std::uint64_t total = 0;
            for (const piece_cost& piece : pieces) {
                total += piece.get_price();
            }
            return total;
        }

        // one entry per item, ordered by item id
        [[nodiscard]] std::vector<material_amount> get_total_materials() const {
            std::vector<std::vector<material_amount>> lists;
            for (const piece_cost& piece : pieces) {
                lists.push_back(piece.get_materials());
            }
            return material_totals(lists);
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_ARMOR_SET_COST_H
