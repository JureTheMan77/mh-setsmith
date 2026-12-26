//
// How the poison of a monster stands at a moment of the fight.
//

#ifndef MHFU_APP_POISON_STATE_H
#define MHFU_APP_POISON_STATE_H

#include <optional>

#include "monster_poison.h"

namespace user_data {
    class poison_state {
    private:
        monster_poison poison;
        int threshold;
        int built = 0;
        int drain_at = 0;
        int growths = 0;
        std::optional<int> until; // while it is poisoned
        double damage = 0;

        void advance(int frame);

    public:
        explicit poison_state(const monster_poison& poison);

        // the frames only go up
        void give(double at, int value);

        // when the next dose is of use: at once, or after the poison when nothing more can build up
        [[nodiscard]] double next_use(double at);

        // of every poison up to now to its end or to the end of the fight
        [[nodiscard]] double get_damage() const {
            return damage;
        }
    };
} // user_data

#endif //MHFU_APP_POISON_STATE_H
