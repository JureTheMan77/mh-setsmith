#include "poison_state.h"

#include <algorithm>
#include <cmath>

#include "class_plan.h"

namespace user_data {
    poison_state::poison_state(const monster_poison& poison) : poison(poison), threshold(poison.get_threshold()) {
    }

    // what built up drains, but not while the monster is poisoned; 0x09ACD860
    void poison_state::advance(const int frame) {
        constexpr int most_growths = 4;
        if (until && *until <= frame) {
            drain_at = *until + 1;
            until.reset();
            if (growths < most_growths) {
                growths++;
                threshold += poison.get_growth();
            }
        }
        while (!until && built > 0 && drain_at <= frame) {
            built = std::max(0, built - poison.get_drain());
            drain_at += poison.get_drain_frames();
        }
    }

    // 0x09AC7450
    void poison_state::give(const double at, const int value) {
        if (threshold <= 0) {
            return;
        }
        const int frame = static_cast<int>(std::ceil(at));
        advance(frame);
        built += value;
        if (until) {
            built = std::min(built, threshold - 1);
            return;
        }
        drain_at = frame + poison.get_drain_frames();
        if (built >= threshold) {
            built = 0;
            until = frame + poison.get_length();
            // the first tick comes at once
            const int last = std::min(*until - 1, static_cast<int>(fight_frames));
            damage += last > frame ? ((last - frame - 1) / poison.get_tick_frames() + 1) * poison.get_tick_damage() : 0;
        }
    }

    double poison_state::next_use(const double at) {
        advance(static_cast<int>(std::ceil(at)));
        return until && built >= threshold - 1 ? *until : at;
    }
} // user_data
