//
// What the Veggie Elder of a zone gives for an item.
//

#ifndef MHFU_APP_VEGGIE_TRADE_H
#define MHFU_APP_VEGGIE_TRADE_H

namespace user_data {
    class veggie_trade {
    private:
        //// these fields cannot be changed
        int given_id;
        int first_id;
        int second_id;
        ////

    public:
        veggie_trade(const int given_id, const int first_id, const int second_id)
            : given_id(given_id), first_id(first_id), second_id(second_id) {
        }

        [[nodiscard]] int get_given_id() const {
            return given_id;
        }

        [[nodiscard]] int get_first_id() const {
            return first_id;
        }

        // one time in five
        [[nodiscard]] int get_second_id() const {
            return second_id;
        }
    };
} // user_data

#endif //MHFU_APP_VEGGIE_TRADE_H
