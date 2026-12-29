//
// One line of what the damage of a weapon is made of.
//

#ifndef MHFU_APP_DAMAGE_PART_H
#define MHFU_APP_DAMAGE_PART_H

#include <string>
#include <utility>

#include "damage_source.h"

namespace user_data {
    class damage_part {
    private:
        //// these fields cannot be changed
        damage_source source;
        int amount; // negative when it takes away
        std::string name;
        int count;
        ////

    public:
        damage_part(const damage_source source, const int amount, std::string name = {}, const int count = 0)
            : source(source), amount(amount), name(std::move(name)), count(count) {
        }

        [[nodiscard]] damage_source get_source() const {
            return source;
        }

        [[nodiscard]] int get_amount() const {
            return amount;
        }

        // of an ammo or a coating, empty for the rest
        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        // how much of it was shot
        [[nodiscard]] int get_count() const {
            return count;
        }

        [[nodiscard]] bool operator==(const damage_part&) const = default;
    };
} // user_data

#endif //MHFU_APP_DAMAGE_PART_H
