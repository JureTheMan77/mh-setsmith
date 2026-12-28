//
// What one part of a monster lets through, in percent.
//

#ifndef MHFU_APP_TARGET_PART_H
#define MHFU_APP_TARGET_PART_H

#include <optional>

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
        int shell_fire;
        int wyvern_fire;
        int low = 0;
        int stun = 0;
        ////

    public:
        target_part(const int cut, const int impact, const int shot, const int fire, const int water, const int ice, const int thunder, const int dragon)
            : cut(cut), impact(impact), shot(shot), fire(fire), water(water), ice(ice), thunder(thunder), dragon(dragon), shell_fire(fire), wyvern_fire(fire) {
        }

        // of a gunlance, whose shells can hit another part than the lance
        [[nodiscard]] target_part with_shells(const int fire_of_shells, const int fire_of_wyvern) const {
            target_part out = *this;
            out.shell_fire = fire_of_shells;
            out.wyvern_fire = fire_of_wyvern;
            return out;
        }

        [[nodiscard]] target_part with_stun(const int share) const {
            target_part out = *this;
            out.stun = share;
            return out;
        }

        // the same part so high above the ground
        [[nodiscard]] target_part raised_to(const int height) const {
            target_part out = *this;
            out.low = height;
            return out;
        }

        // above the ground
        [[nodiscard]] int get_low() const {
            return low;
        }

        // by a hit that gets as high as top, one without a top reaches everything
        [[nodiscard]] bool is_reached_by(const std::optional<int>& top) const {
            return !top || *top > low;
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

        // the share of what stuns the monster, in percent
        [[nodiscard]] int get_stun() const {
            return stun;
        }

        [[nodiscard]] int get_shell_fire() const {
            return shell_fire;
        }

        [[nodiscard]] int get_wyvern_fire() const {
            return wyvern_fire;
        }

        [[nodiscard]] bool operator==(const target_part&) const = default;
    };
} // user_data

#endif //MHFU_APP_TARGET_PART_H
