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
        std::optional<unlock_rule> after;
        ////

    public:
        shop_row(const int item_id, const int price, std::optional<unlock_rule> after)
            : item_id(item_id), price(price), after(std::move(after)) {
        }

        [[nodiscard]] int get_item_id() const {
            return item_id;
        }

        // in zenny, Pokke Points where they are taken
        [[nodiscard]] int get_price() const {
            return price;
        }

        // nothing for what is there from the start
        [[nodiscard]] const std::optional<unlock_rule>& get_after() const {
            return after;
        }
    };
} // user_data

#endif //MHFU_APP_SHOP_ROW_H
