//
// An item of the box at the camp of a quest.
//

#ifndef MHFU_APP_SUPPLY_ROW_H
#define MHFU_APP_SUPPLY_ROW_H

namespace user_data {
    class supply_row {
    private:
        //// these fields cannot be changed
        int item_id;
        int amount;
        ////

    public:
        supply_row(const int item_id, const int amount)
            : item_id(item_id), amount(amount) {
        }

        [[nodiscard]] int get_item_id() const {
            return item_id;
        }

        [[nodiscard]] int get_amount() const {
            return amount;
        }

        [[nodiscard]] bool operator==(const supply_row&) const = default;
    };
} // user_data

#endif //MHFU_APP_SUPPLY_ROW_H
