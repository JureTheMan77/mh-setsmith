//
// How far the hunter is with a goal: the pieces and the weapon in hand, the money still needed and whether everything is there.
//

#ifndef MHFU_APP_GOAL_PROGRESS_H
#define MHFU_APP_GOAL_PROGRESS_H

#include <array>
#include <cstdint>
#include <optional>

#include "set_cost.h"

namespace user_data {
    class goal_progress {
    private:
        std::array<bool, 5> pieces_owned;
        std::optional<bool> weapon_owned; // nothing for a set without a weapon
        std::uint64_t price;
        bool unknown;
        bool done;

    public:
        goal_progress(const std::array<bool, 5> pieces_owned, const std::optional<bool> weapon_owned, const std::uint64_t price, const bool unknown, const bool done)
            : pieces_owned(pieces_owned), weapon_owned(weapon_owned), price(price), unknown(unknown), done(done) {
        }

        // helmet to leggings
        [[nodiscard]] const std::array<bool, 5>& get_pieces_owned() const {
            return pieces_owned;
        }

        [[nodiscard]] std::optional<bool> get_weapon_owned() const {
            return weapon_owned;
        }

        [[nodiscard]] int get_owned_count() const;

        // what the hunter does not have, only what is known
        [[nodiscard]] std::uint64_t get_price() const {
            return price;
        }

        [[nodiscard]] bool has_unknown() const {
            return unknown;
        }

        // every piece, every jewel as often as needed and the weapon
        [[nodiscard]] bool is_done() const {
            return done;
        }
    };

    [[nodiscard]] goal_progress progress_of(const set_cost& cost);
} // user_data

#endif //MHFU_APP_GOAL_PROGRESS_H
