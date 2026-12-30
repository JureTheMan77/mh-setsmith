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
        double shot_spread;
        double shot_fall;
        double shot_sway;
        ////

    public:
        // a test holds these against the CODE_VALUE
        static constexpr double barrel_speed = 0.05;
        static constexpr double barrel_fall = -0.2;
        static constexpr double barrel_sway = -2;

        bowgun_stats(const int reload, const int recoil, const std::array<int, 5>& stage_attack, std::vector<loaded_ammo> ammo = {}, const double shot_speed = 1,
                     const double shot_reach = 1, const double shot_spread = 1, const double shot_fall = 1, const double shot_sway = 1)
            : reload(reload), recoil(recoil), stage_attack(stage_attack), ammo(std::move(ammo)), shot_speed(shot_speed), shot_reach(shot_reach), shot_spread(shot_spread), shot_fall(shot_fall), shot_sway(shot_sway) {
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

        // Long Barrel and Power Barrel make the shots faster and straighter
        [[nodiscard]] bowgun_stats with_barrel() const {
            bowgun_stats out = *this;
            out.shot_speed += barrel_speed;
            out.shot_fall += barrel_fall;
            out.shot_sway += barrel_sway;
            return out;
        }

        // what chance does to the way of the shots times these
        [[nodiscard]] bowgun_stats drifting(const double fall_times, const double sway_times) const {
            bowgun_stats out = *this;
            out.shot_fall *= fall_times;
            out.shot_sway *= sway_times;
            return out;
        }

        // the speed of the ammo times this, at the last stage
        [[nodiscard]] double get_shot_speed() const {
            return shot_speed;
        }

        // its ranges times this
        [[nodiscard]] double get_shot_reach() const {
            return shot_reach;
        }

        // what chance does to the speed times this
        [[nodiscard]] double get_shot_spread() const {
            return shot_spread;
        }

        // what chance does to the fall of the ammo times this
        [[nodiscard]] double get_shot_fall() const {
            return shot_fall;
        }

        // the sway of the ammo times this
        [[nodiscard]] double get_shot_sway() const {
            return shot_sway;
        }
    };
} // user_data

#endif //MHFU_APP_BOWGUN_STATS_H
