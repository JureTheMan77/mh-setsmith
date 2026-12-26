#include "poison.h"

#include "poison_state.h"

namespace user_data {
    double poison_damage(const monster_poison& poison, const std::vector<poison_dose>& doses) {
        poison_state state(poison);
        for (const poison_dose& one : doses) {
            state.give(one.get_at(), one.get_value());
        }
        return state.get_damage();
    }
} // user_data
