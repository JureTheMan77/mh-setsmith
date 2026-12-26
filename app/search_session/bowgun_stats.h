//
// What only bowguns have, as the game stores it.
//

#ifndef MHFU_APP_BOWGUN_STATS_H
#define MHFU_APP_BOWGUN_STATS_H

#include <array>
#include <utility>
#include <vector>

#include "loaded_ammo.h"

namespace user_data {
    class bowgun_stats {
    private:
        //// these fields cannot be changed
        int reload; // 0 slowest to 9 fastest
        int recoil; // 0 strongest to 6 weakest
        std::array<int, 5> stage_attack; // raw attack by stage, Mod Level 1 first
        std::vector<loaded_ammo> ammo;
        ////

    public:
        bowgun_stats(const int reload, const int recoil, const std::array<int, 5>& stage_attack, std::vector<loaded_ammo> ammo = {})
            : reload(reload), recoil(recoil), stage_attack(stage_attack), ammo(std::move(ammo)) {
        }

        [[nodiscard]] int get_reload() const {
            return reload;
        }

        [[nodiscard]] int get_recoil() const {
            return recoil;
        }

        [[nodiscard]] const std::array<int, 5>& get_stage_attack() const {
            return stage_attack;
        }

        // that hurts a monster
        [[nodiscard]] const std::vector<loaded_ammo>& get_ammo() const {
            return ammo;
        }
    };
} // user_data

#endif //MHFU_APP_BOWGUN_STATS_H
