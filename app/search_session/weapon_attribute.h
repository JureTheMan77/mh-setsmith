//
// The elements and statuses a weapon can have.
//

#ifndef MHFU_APP_WEAPON_ATTRIBUTE_H
#define MHFU_APP_WEAPON_ATTRIBUTE_H

namespace user_data {
    enum class weapon_attribute { fire, water, thunder, dragon, ice, poison, paralysis, sleep };

    [[nodiscard]] constexpr bool is_status(const weapon_attribute kind) {
        return kind == weapon_attribute::poison || kind == weapon_attribute::paralysis || kind == weapon_attribute::sleep;
    }
} // user_data

#endif //MHFU_APP_WEAPON_ATTRIBUTE_H
