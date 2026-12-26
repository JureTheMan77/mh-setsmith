//
// How much of a cut and of an impact the attacks of a class are, in percent.
//

#ifndef MHFU_APP_CLASS_FACTOR_H
#define MHFU_APP_CLASS_FACTOR_H

namespace user_data {
    class class_factor {
    private:
        //// these fields cannot be changed
        int cut;
        int impact;
        ////

    public:
        class_factor(const int cut, const int impact) : cut(cut), impact(impact) {
        }

        [[nodiscard]] int get_cut() const {
            return cut;
        }

        [[nodiscard]] int get_impact() const {
            return impact;
        }
    };
} // user_data

#endif //MHFU_APP_CLASS_FACTOR_H
