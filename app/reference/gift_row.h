//
// What a villager gives once.
//

#ifndef MHFU_APP_GIFT_ROW_H
#define MHFU_APP_GIFT_ROW_H

#include <optional>
#include <utility>

#include "unlock_rule.h"

namespace user_data {
    class gift_row {
    private:
        //// these fields cannot be changed
        int item_id;
        std::optional<int> amount;
        std::optional<unlock_rule> after;
        ////

    public:
        gift_row(const int item_id, const std::optional<int> amount, std::optional<unlock_rule> after)
            : item_id(item_id), amount(amount), after(std::move(after)) {
        }

        [[nodiscard]] int get_item_id() const {
            return item_id;
        }

        // nothing where it depends on the hunter
        [[nodiscard]] std::optional<int> get_amount() const {
            return amount;
        }

        // nothing where it takes something other than quests
        [[nodiscard]] const std::optional<unlock_rule>& get_after() const {
            return after;
        }
    };
} // user_data

#endif //MHFU_APP_GIFT_ROW_H
