#include "poison.h"

#include <algorithm>

#include "class_plan.h"
#include "poison_state.h"

namespace user_data {
    // every poisoning begins with a tick
    double most_poison(const monster_poison& poison) {
        return poison.get_tick_damage() * (fight_frames / poison.get_tick_frames() + fight_frames / std::max(poison.get_length(), 1) + 1);
    }

    double poison_damage(const monster_poison& poison, const std::vector<poison_dose>& doses) {
        poison_state state(poison);
        for (const poison_dose& one : doses) {
            state.give(one.get_at(), one.get_value());
        }
        return state.get_damage();
    }
} // user_data
