//
// One line of what the damage of a weapon is made of.
//

#ifndef MHFU_APP_DAMAGE_PART_H
#define MHFU_APP_DAMAGE_PART_H

#include "damage_source.h"

namespace user_data {
    class damage_part {
    private:
        //// these fields cannot be changed
        damage_source source;
        int amount; // negative when it takes away
        ////

    public:
        damage_part(const damage_source source, const int amount) : source(source), amount(amount) {
        }

        [[nodiscard]] damage_source get_source() const {
            return source;
        }

        [[nodiscard]] int get_amount() const {
            return amount;
        }

        [[nodiscard]] bool operator==(const damage_part&) const = default;
    };
} // user_data

#endif //MHFU_APP_DAMAGE_PART_H
