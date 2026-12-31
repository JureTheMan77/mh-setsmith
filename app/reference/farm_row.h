//
// What a place of the Pokke Farm gives.
//

#ifndef MHFU_APP_FARM_ROW_H
#define MHFU_APP_FARM_ROW_H

namespace user_data {
    class farm_row {
    private:
        //// these fields cannot be changed
        int item_id;
        int amount;
        double least;
        double most;
        ////

    public:
        farm_row(const int item_id, const int amount, const double least, const double most)
            : item_id(item_id), amount(amount), least(least), most(most) {
        }

        [[nodiscard]] int get_item_id() const {
            return item_id;
        }

        [[nodiscard]] int get_amount() const {
            return amount;
        }

        // in percent, by the spot of the mine, the way the bugs are caught or whether it is the first thing in the cave
        [[nodiscard]] double get_least() const {
            return least;
        }

        [[nodiscard]] double get_most() const {
            return most;
        }
    };
} // user_data

#endif //MHFU_APP_FARM_ROW_H
