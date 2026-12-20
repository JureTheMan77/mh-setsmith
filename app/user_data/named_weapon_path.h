//
// The way to the weapon of a goal by name: the chain from a root to it, where on it the player starts and how.
//

#ifndef MHFU_APP_NAMED_WEAPON_PATH_H
#define MHFU_APP_NAMED_WEAPON_PATH_H

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "data_structures/step_kind.h"

namespace user_data {
    class named_weapon_path {
    private:
        std::vector<std::string> chain;
        std::size_t start_index;
        data_structures::step_kind start; // owned, forge, ticket or felyne

    public:
        named_weapon_path(std::vector<std::string> chain, const std::size_t start_index, const data_structures::step_kind start)
            : chain(std::move(chain)), start_index(start_index), start(start) {
        }

        [[nodiscard]] const std::vector<std::string>& get_chain() const {
            return chain;
        }

        [[nodiscard]] std::size_t get_start_index() const {
            return start_index;
        }

        [[nodiscard]] data_structures::step_kind get_start() const {
            return start;
        }

        [[nodiscard]] bool operator==(const named_weapon_path&) const = default;
    };
} // user_data

#endif //MHFU_APP_NAMED_WEAPON_PATH_H
