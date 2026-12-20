//
// one weapon on a path, with what it takes to get it
//

#ifndef MHFU_SET_SEARCH_WEAPON_STEP_H
#define MHFU_SET_SEARCH_WEAPON_STEP_H
#include <cstdint>
#include <utility>
#include <vector>

#include "material_amount.h"
#include "step_kind.h"
#include "weapon.h"

namespace data_structures {
    class weapon_step {
    private:
        //// these fields cannot be changed
        data_structures::weapon reached;
        step_kind kind;
        // zero for a weapon the player owns
        std::uint32_t price;
        std::vector<material_amount> materials;
        ////
    public:
        weapon_step(data_structures::weapon reached, const step_kind kind, const std::uint32_t price, std::vector<material_amount> materials)
            : reached(std::move(reached)), kind(kind), price(price), materials(std::move(materials)) {
        }

        [[nodiscard]] const data_structures::weapon& get_weapon() const {
            return reached;
        }

        [[nodiscard]] step_kind get_kind() const {
            return kind;
        }

        [[nodiscard]] std::uint32_t get_price() const {
            return price;
        }

        [[nodiscard]] const std::vector<material_amount>& get_materials() const {
            return materials;
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_WEAPON_STEP_H
