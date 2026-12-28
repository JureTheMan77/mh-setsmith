//
// One hit of a move.
//

#ifndef MHFU_APP_MOVE_HIT_H
#define MHFU_APP_MOVE_HIT_H

#include <optional>

#include "hit_kind.h"

namespace user_data {
    class move_hit {
    private:
        //// these fields cannot be changed
        hit_kind kind;
        int at;
        int power;
        int freeze;
        int spirit;
        int factor;
        bool well_timed;
        std::optional<int> top;
        int stun;
        ////

    public:
        move_hit(const hit_kind kind, const int at, const int power, const int freeze, const int spirit, const int factor, const bool well_timed, const std::optional<int> top = std::nullopt, const int stun = 0)
            : kind(kind), at(at), power(power), freeze(freeze), spirit(spirit), factor(factor), well_timed(well_timed), top(top), stun(stun) {
        }

        [[nodiscard]] hit_kind get_kind() const {
            return kind;
        }

        // units from the start of the move, 60 in a second
        [[nodiscard]] int get_at() const {
            return at;
        }

        // in percent of the attack, 0 for all but the blade
        [[nodiscard]] int get_power() const {
            return power;
        }

        // how long a good hit holds the animation
        [[nodiscard]] int get_freeze() const {
            return freeze;
        }

        // what it adds to the spirit gauge
        [[nodiscard]] int get_spirit() const {
            return spirit;
        }

        // of the sharpness in percent, above 100 for a charged slash
        [[nodiscard]] int get_factor() const {
            return factor;
        }

        // whether the swing has a good part to hit with
        [[nodiscard]] bool is_well_timed() const {
            return well_timed;
        }

        // before the part takes its share
        [[nodiscard]] int get_stun() const {
            return stun;
        }

        // how high above the ground the blade gets, empty for a shell
        [[nodiscard]] const std::optional<int>& get_top() const {
            return top;
        }
    };
} // user_data

#endif //MHFU_APP_MOVE_HIT_H
