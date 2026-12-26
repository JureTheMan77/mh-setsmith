//
// One of the arrows a shot of a bow is made of.
//

#ifndef MHFU_APP_ARROW_H
#define MHFU_APP_ARROW_H

namespace user_data {
    class arrow {
    private:
        //// these fields cannot be changed
        int power;
        int most_hits;
        ////

    public:
        arrow(const int power, const int most_hits) : power(power), most_hits(most_hits) {
        }

        // percent of the attack for each hit
        [[nodiscard]] int get_power() const {
            return power;
        }

        // more than one when it goes through
        [[nodiscard]] int get_most_hits() const {
            return most_hits;
        }
    };
} // user_data

#endif //MHFU_APP_ARROW_H
