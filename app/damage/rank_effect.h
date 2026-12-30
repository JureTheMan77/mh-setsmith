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
        int health = 0;
        int quest_frames = 0;
        int growths = 0;
        double attack = 1;
        ////

    public:
        rank_effect(const hunt_rank rank, const double damage, const double part_health, std::shared_ptr<const body_motion> motion) : rank(rank), damage(damage), part_health(part_health), motion(std::move(motion)) {
        }

        // of a whole monster, the time of its quest and how many times its thresholds grow
        [[nodiscard]] rank_effect with_health(const int whole, const int frames, const int most_growths) const {
            rank_effect out = *this;
            out.health = whole;
            out.quest_frames = frames;
            out.growths = most_growths;
            return out;
        }

        [[nodiscard]] rank_effect with_attack(const double factor) const {
            rank_effect out = *this;
            out.attack = factor;
            return out;
        }

        // times the might of its attacks
        [[nodiscard]] double get_attack() const {
            return attack;
        }

        // 0 when it never dies
        [[nodiscard]] int get_health() const {
            return health;
        }

        [[nodiscard]] int get_quest_frames() const {
            return quest_frames;
        }

        // of the threshold of every status and the poison
        [[nodiscard]] int get_growths() const {
            return growths;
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
