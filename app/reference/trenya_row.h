//
// What the Felyne Trenya can bring from a place.
//

#ifndef MHFU_APP_TRENYA_ROW_H
#define MHFU_APP_TRENYA_ROW_H

namespace user_data {
    class trenya_row {
    private:
        //// these fields cannot be changed
        int item_id;
        int amount;
        double chance;
        ////

    public:
        trenya_row(const int item_id, const int amount, const double chance)
            : item_id(item_id), amount(amount), chance(chance) {
        }

        [[nodiscard]] int get_item_id() const {
            return item_id;
        }

        [[nodiscard]] int get_amount() const {
            return amount;
        }

        // of each thing he brings, in percent
        [[nodiscard]] double get_chance() const {
            return chance;
        }
    };
} // user_data

#endif //MHFU_APP_TRENYA_ROW_H
