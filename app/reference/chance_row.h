//
// An item of a list of which the game gives one.
//

#ifndef MHFU_APP_CHANCE_ROW_H
#define MHFU_APP_CHANCE_ROW_H

namespace user_data {
    class chance_row {
    private:
        //// these fields cannot be changed
        int item_id;
        int amount;
        int chance; // in percent
        ////

    public:
        chance_row(const int item_id, const int amount, const int chance)
            : item_id(item_id), amount(amount), chance(chance) {
        }

        [[nodiscard]] int get_item_id() const {
            return item_id;
        }

        [[nodiscard]] int get_amount() const {
            return amount;
        }

        [[nodiscard]] int get_chance() const {
            return chance;
        }

        [[nodiscard]] bool operator==(const chance_row&) const = default;
    };
} // user_data

#endif //MHFU_APP_CHANCE_ROW_H
