//
// An element or status with its value, the stored one in weapon_stats and ten times that in weapon_values.
//

#ifndef MHFU_APP_ATTRIBUTE_VALUE_H
#define MHFU_APP_ATTRIBUTE_VALUE_H

#include "weapon_attribute.h"

namespace user_data {
    class attribute_value {
    private:
        //// these fields cannot be changed
        weapon_attribute kind;
        int value;
        ////

    public:
        attribute_value(const weapon_attribute kind, const int value) : kind(kind), value(value) {
        }

        [[nodiscard]] weapon_attribute get_kind() const {
            return kind;
        }

        [[nodiscard]] int get_value() const {
            return value;
        }

        [[nodiscard]] bool operator==(const attribute_value&) const = default;
    };
} // user_data

#endif //MHFU_APP_ATTRIBUTE_VALUE_H
