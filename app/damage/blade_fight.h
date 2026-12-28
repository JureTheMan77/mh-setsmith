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
        whetstone_use use;
        damage_split damage;
        double now = 0;
        double left; // of the bar
        double attacking = 0;
        int sharpenings = 0;
        double stopped = 0;
        std::vector<hit_run> hits;
        double stun = 0;

        void strike(const chain& one, double times);
        [[nodiscard]] double attack(int colour, double wear, bool to_the_end);
        void use_up(int level);
        void blunt();
        [[nodiscard]] bool sharpen();
        [[nodiscard]] double play_when_due(int colour, double reserve);
        [[nodiscard]] double next_recital(int colour);

    public:
        blade_fight(blade_plans& plans, song_plan songs, const whetstone_use& use);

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

        // that the part lets through
        [[nodiscard]] double get_stun() const {
            return stun;
        }

        [[nodiscard]] const whetstone_use& get_use() const {
            return use;
        }

        // the frames spent on attacks
        [[nodiscard]] double get_attacking() const {
            return attacking;
        }

        // the frames spent on whetstones, with the draw attacks
        [[nodiscard]] double get_stopped() const {
            return stopped;
        }

        [[nodiscard]] const song_plan& get_songs() const {
            return songs;
        }
    };
} // user_data

#endif //MHFU_APP_BLADE_FIGHT_H
