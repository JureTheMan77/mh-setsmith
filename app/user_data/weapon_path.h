//
// One way to a weapon: a chain from a root to it, where on the chain the player starts and how.
//

#ifndef MHFU_APP_WEAPON_PATH_H
#define MHFU_APP_WEAPON_PATH_H

#include <cstddef>
#include <utility>
#include <vector>

#include "data_structures/step_kind.h"

namespace user_data {
    class weapon_path {
    private:
        //// these fields cannot be changed
        std::vector<int> chain; // weapon ids from the root to the weapon
        std::size_t start_index;
        data_structures::step_kind start; // owned, forge, ticket or felyne
        ////

    public:
        weapon_path(std::vector<int> chain, const std::size_t start_index, const data_structures::step_kind start)
            : chain(std::move(chain)), start_index(start_index), start(start) {
        }

        [[nodiscard]] const std::vector<int>& get_chain() const {
            return chain;
        }

        [[nodiscard]] std::size_t get_start_index() const {
            return start_index;
        }

        [[nodiscard]] data_structures::step_kind get_start() const {
            return start;
        }

        [[nodiscard]] bool operator==(const weapon_path&) const = default;
    };
} // user_data

#endif //MHFU_APP_WEAPON_PATH_H
