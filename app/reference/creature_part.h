//
// What one part of a monster lets through, with the number the game has for it.
//

#ifndef MHFU_APP_CREATURE_PART_H
#define MHFU_APP_CREATURE_PART_H

#include <utility>

#include "damage/target_part.h"

namespace user_data {
    class creature_part {
    private:
        //// these fields cannot be changed
        int number; // of the names in body_parts_of
        target_part share;
        ////

    public:
        creature_part(const int number, target_part share)
            : number(number), share(std::move(share)) {
        }

        [[nodiscard]] int get_number() const {
            return number;
        }

        [[nodiscard]] const target_part& get_share() const {
            return share;
        }
    };
} // user_data

#endif //MHFU_APP_CREATURE_PART_H
