//
// one upgrade step of an armor piece at the smithy
//

#ifndef MHFU_SET_SEARCH_ARMOR_UPGRADE_STEP_H
#define MHFU_SET_SEARCH_ARMOR_UPGRADE_STEP_H

#include <cstdint>
#include <utility>

#include "material_amount.h"

namespace data_structures {
    class armor_upgrade_step {
    private:
        //// these fields cannot be changed
        int level; // the level the step reaches, from 1
        std::uint32_t price;
        material_amount sphere;
        bool extended; // only with save game flag 0xE
        ////

    public:
        armor_upgrade_step(const int level, const std::uint32_t price, material_amount sphere, const bool extended)
            : level(level), price(price), sphere(std::move(sphere)), extended(extended) {
        }

        [[nodiscard]] int get_level() const {
            return level;
        }

        [[nodiscard]] std::uint32_t get_price() const {
            return price;
        }

        [[nodiscard]] const material_amount& get_sphere() const {
            return sphere;
        }

        [[nodiscard]] bool is_extended() const {
            return extended;
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_ARMOR_UPGRADE_STEP_H
