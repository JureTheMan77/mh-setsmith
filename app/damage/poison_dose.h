//
// The poison of one hit.
//

#ifndef MHFU_APP_POISON_DOSE_H
#define MHFU_APP_POISON_DOSE_H

namespace user_data {
    class poison_dose {
    private:
        //// these fields cannot be changed
        double at;
        int value;
        ////

    public:
        poison_dose(const double at, const int value) : at(at), value(value) {
        }

        // the frame of the fight, 30 in a second
        [[nodiscard]] double get_at() const {
            return at;
        }

        [[nodiscard]] int get_value() const {
            return value;
        }
    };
} // user_data

#endif //MHFU_APP_POISON_DOSE_H
