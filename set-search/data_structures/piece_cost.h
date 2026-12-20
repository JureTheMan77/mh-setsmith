//
// what one way to get an armor piece costs
//

#ifndef MHFU_SET_SEARCH_PIECE_COST_H
#define MHFU_SET_SEARCH_PIECE_COST_H

#include <cstdint>
#include <utility>
#include <vector>

#include "material_amount.h"
#include "piece_choice.h"

namespace data_structures {
    class piece_cost {
    private:
        //// these fields cannot be changed
        piece_choice choice;
        std::uint32_t price;
        std::vector<material_amount> materials;
        ////

    public:
        piece_cost(const piece_choice choice, const std::uint32_t price, std::vector<material_amount> materials)
            : choice(choice), price(price), materials(std::move(materials)) {
        }

        [[nodiscard]] const piece_choice& get_choice() const {
            return choice;
        }

        [[nodiscard]] std::uint32_t get_price() const {
            return price;
        }

        [[nodiscard]] const std::vector<material_amount>& get_materials() const {
            return materials;
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_PIECE_COST_H
