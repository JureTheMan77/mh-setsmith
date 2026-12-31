//
// A deed a gift is for and how much of it.
//

#ifndef MHFU_APP_GIFT_REASON_H
#define MHFU_APP_GIFT_REASON_H

#include "gift_deed.h"

namespace user_data {
    class gift_reason {
    private:
        //// these fields cannot be changed
        gift_deed deed;
        int number;
        ////

    public:
        gift_reason(const gift_deed deed, const int number) : deed(deed), number(number) {
        }

        [[nodiscard]] gift_deed get_deed() const {
            return deed;
        }

        // how many combinations, the monster, points, the cooks of ten meals, the level, how often or how much zenny
        [[nodiscard]] int get_number() const {
            return number;
        }

        [[nodiscard]] bool operator==(const gift_reason&) const = default;
    };
} // user_data

#endif //MHFU_APP_GIFT_REASON_H
