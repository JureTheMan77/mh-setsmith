//
// one weapon the smithy can give for a stone, a recipe the game lists as ??????
//

#ifndef MHFU_SET_SEARCH_WEAPON_DRAW_H
#define MHFU_SET_SEARCH_WEAPON_DRAW_H
#include <utility>

#include "material_amount.h"

namespace data_structures {
    class weapon_draw {
    private:
        //// these fields cannot be changed
        int weapon_id;
        material_amount stone;
        int chance; // in percent
        ////
    public:
        weapon_draw(const int weapon_id, material_amount stone, const int chance) : weapon_id(weapon_id), stone(std::move(stone)), chance(chance) {
        }

        [[nodiscard]] int get_weapon_id() const {
            return weapon_id;
        }

        [[nodiscard]] const material_amount& get_stone() const {
            return stone;
        }

        [[nodiscard]] int get_chance() const {
            return chance;
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_WEAPON_DRAW_H
