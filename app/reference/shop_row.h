//
// What a shop sells.
//

#ifndef MHFU_APP_SHOP_ROW_H
#define MHFU_APP_SHOP_ROW_H

#include <optional>
#include <utility>

#include "unlock_rule.h"

namespace user_data {
    class shop_row {
    private:
        //// these fields cannot be changed
        int item_id;
        int price;
        int least_price;
        std::optional<unlock_rule> after;
        bool sometimes;
        ////

    public:
        shop_row(const int item_id, const int price, const int least_price, std::optional<unlock_rule> after, const bool sometimes)
            : item_id(item_id), price(price), least_price(least_price), after(std::move(after)), sometimes(sometimes) {
        }

        [[nodiscard]] int get_item_id() const {
            return item_id;
        }

        // in zenny, Pokke Points where they are taken
        [[nodiscard]] int get_price() const {
            return price;
        }

        // lower where the traveller has offers at half the price
        [[nodiscard]] int get_least_price() const {
            return least_price;
        }

        // nothing for what is there from the start
        [[nodiscard]] const std::optional<unlock_rule>& get_after() const {
            return after;
        }

        // not in every offer of the traveller
        [[nodiscard]] bool is_sometimes() const {
            return sometimes;
        }
    };
} // user_data

#endif //MHFU_APP_SHOP_ROW_H
