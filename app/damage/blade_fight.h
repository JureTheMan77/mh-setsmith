//
// Five minutes of a blade on one part of the monster.
//

#ifndef MHFU_APP_BLADE_FIGHT_H
#define MHFU_APP_BLADE_FIGHT_H

#include <vector>

#include "blade_plans.h"
#include "damage_split.h"
#include "hit_run.h"
#include "song_plan.h"

namespace user_data {
    class blade_fight {
    private:
        blade_plans* plans; // outlives the fight
        song_plan songs;
        damage_split damage;
        double now = 0;
        double attacking = 0;
        int sharpenings = 0;
        std::vector<hit_run> hits;

        void strike(const chain& one, double times);
        void attack(int colour, double wear);
        [[nodiscard]] double play_when_due(int colour, double reserve);
        [[nodiscard]] double next_recital(int colour);
        [[nodiscard]] double rate_of(int colour);
        [[nodiscard]] bool worth_sharpening();

    public:
        blade_fight(blade_plans& plans, song_plan songs);

        // once
        void run();

        [[nodiscard]] const damage_split& get_damage() const {
            return damage;
        }

        [[nodiscard]] int get_sharpenings() const {
            return sharpenings;
        }

        // in the order they land
        [[nodiscard]] const std::vector<hit_run>& get_hits() const {
            return hits;
        }

        // the frames spent on attacks
        [[nodiscard]] double get_attacking() const {
            return attacking;
        }

        [[nodiscard]] const song_plan& get_songs() const {
            return songs;
        }
    };
} // user_data

#endif //MHFU_APP_BLADE_FIGHT_H
