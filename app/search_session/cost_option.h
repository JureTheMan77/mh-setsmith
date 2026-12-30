//
// One way a row can be got and what the whole row then costs.
//

#ifndef MHFU_APP_COST_OPTION_H
#define MHFU_APP_COST_OPTION_H

#include <cstdint>
#include <optional>
#include <utility>

#include "user_data/cost_way.h"

namespace user_data {
    class cost_option {
    private:
        //// these fields cannot be changed
        cost_way way;
        std::optional<std::uint64_t> price; // nullopt when the game has no price
        ////

    public:
        cost_option(cost_way way, const std::optional<std::uint64_t> price) : way(std::move(way)), price(price) {
        }

        [[nodiscard]] const cost_way& get_way() const {
            return way;
        }

        [[nodiscard]] std::optional<std::uint64_t> get_price() const {
            return price;
        }
    };
} // user_data

#endif //MHFU_APP_COST_OPTION_H
