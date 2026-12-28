//
// What the rank of the quest makes of a monster.
//

#ifndef MHFU_APP_RANK_EFFECT_H
#define MHFU_APP_RANK_EFFECT_H

#include <memory>
#include <utility>

#include "body_motion.h"
#include "hunt_rank.h"

namespace user_data {
    class rank_effect {
    private:
        //// these fields cannot be changed
        hunt_rank rank;
        double damage;
        double part_health;
        std::shared_ptr<const body_motion> motion; // ranks can share it
        ////

    public:
        rank_effect(const hunt_rank rank, const double damage, const double part_health, std::shared_ptr<const body_motion> motion) : rank(rank), damage(damage), part_health(part_health), motion(std::move(motion)) {
        }

        [[nodiscard]] hunt_rank get_rank() const {
            return rank;
        }

        // the part of every hit that counts
        [[nodiscard]] double get_damage() const {
            return damage;
        }

        // times the health of every part
        [[nodiscard]] double get_part_health() const {
            return part_health;
        }

        [[nodiscard]] const body_motion& get_motion() const {
            return *motion;
        }
    };
} // user_data

#endif //MHFU_APP_RANK_EFFECT_H
