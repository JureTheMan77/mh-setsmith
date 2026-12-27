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
        double shot_speed;
        double shot_reach;
        ////

    public:
        bowgun_stats(const int reload, const int recoil, const std::array<int, 5>& stage_attack, std::vector<loaded_ammo> ammo = {}, const double shot_speed = 1,
                     const double shot_reach = 1)
            : reload(reload), recoil(recoil), stage_attack(stage_attack), ammo(std::move(ammo)), shot_speed(shot_speed), shot_reach(shot_reach) {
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

        // the speed of the ammo times this, at the last stage
        [[nodiscard]] double get_shot_speed() const {
            return shot_speed;
        }

        // its ranges times this
        [[nodiscard]] double get_shot_reach() const {
            return shot_reach;
        }
    };
} // user_data

#endif //MHFU_APP_BOWGUN_STATS_H
