//
// The refit of the bowgun of a set from the state the hunter gets it in to the chosen one.
//

#ifndef MHFU_APP_BOWGUN_UPGRADE_H
#define MHFU_APP_BOWGUN_UPGRADE_H

#include <cstdint>
#include <utility>

#include "data_structures/bowgun_state.h"

namespace user_data {
    class bowgun_upgrade {
    private:
        //// these fields cannot be changed
        data_structures::bowgun_state from;
        data_structures::bowgun_state to;
        std::uint64_t price;
        ////

    public:
        bowgun_upgrade(data_structures::bowgun_state from, data_structures::bowgun_state to, const std::uint64_t price)
            : from(std::move(from)), to(std::move(to)), price(price) {
        }

        [[nodiscard]] const data_structures::bowgun_state& get_from() const {
            return from;
        }

        [[nodiscard]] const data_structures::bowgun_state& get_to() const {
            return to;
        }

        [[nodiscard]] std::uint64_t get_price() const {
            return price;
        }
    };
} // user_data

#endif //MHFU_APP_BOWGUN_UPGRADE_H
