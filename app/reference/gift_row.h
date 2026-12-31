//
// What a villager gives.
//

#ifndef MHFU_APP_GIFT_ROW_H
#define MHFU_APP_GIFT_ROW_H

#include <optional>
#include <utility>

#include "gift_reason.h"
#include "unlock_rule.h"
#include "villager.h"

namespace user_data {
    class gift_row {
    private:
        //// these fields cannot be changed
        villager giver;
        int item_id;
        int amount;
        std::optional<unlock_rule> after;
        std::optional<gift_reason> reason;
        ////

    public:
        gift_row(const villager giver, const int item_id, const int amount, std::optional<unlock_rule> after, const std::optional<gift_reason>& reason)
            : giver(giver), item_id(item_id), amount(amount), after(std::move(after)), reason(reason) {
        }

        [[nodiscard]] villager get_giver() const {
            return giver;
        }

        [[nodiscard]] int get_item_id() const {
            return item_id;
        }

        [[nodiscard]] int get_amount() const {
            return amount;
        }

        // nothing for a gift with a reason
        [[nodiscard]] const std::optional<unlock_rule>& get_after() const {
            return after;
        }

        // nothing for a gift after quests
        [[nodiscard]] const std::optional<gift_reason>& get_reason() const {
            return reason;
        }
    };
} // user_data

#endif //MHFU_APP_GIFT_ROW_H
