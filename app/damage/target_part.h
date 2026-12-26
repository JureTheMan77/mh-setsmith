//
// What one part of a monster lets through, in percent.
//

#ifndef MHFU_APP_TARGET_PART_H
#define MHFU_APP_TARGET_PART_H

#include "search_session/weapon_attribute.h"

namespace user_data {
    class target_part {
    private:
        //// these fields cannot be changed
        int cut;
        int impact;
        int shot;
        int fire;
        int water;
        int ice;
        int thunder;
        int dragon;
        ////

    public:
        target_part(const int cut, const int impact, const int shot, const int fire, const int water, const int ice, const int thunder, const int dragon)
            : cut(cut), impact(impact), shot(shot), fire(fire), water(water), ice(ice), thunder(thunder), dragon(dragon) {
        }

        [[nodiscard]] int get_cut() const {
            return cut;
        }

        [[nodiscard]] int get_impact() const {
            return impact;
        }

        [[nodiscard]] int get_shot() const {
            return shot;
        }

        // 0 for a status, it does no damage by itself
        [[nodiscard]] int get_element(const weapon_attribute kind) const {
            switch (kind) {
                case weapon_attribute::fire: return fire;
                case weapon_attribute::water: return water;
                case weapon_attribute::ice: return ice;
                case weapon_attribute::thunder: return thunder;
                case weapon_attribute::dragon: return dragon;
                case weapon_attribute::poison:
                case weapon_attribute::paralysis:
                case weapon_attribute::sleep: break;
            }
            return 0;
        }

        [[nodiscard]] bool operator==(const target_part&) const = default;
    };
} // user_data

#endif //MHFU_APP_TARGET_PART_H
