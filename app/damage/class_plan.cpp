#include "class_plan.h"

#include "blade_chain.h"
#include "dual_blades_plan.h"
#include "gunlance_plan.h"
#include "long_sword_plan.h"

namespace user_data {
    fight_plan class_plan(const attacker& weapon, const target_part& part, const int colour, const move_book& book, const double frames_of_wear) {
        using enum data_structures::weapon_class;
        switch (weapon.get_class()) {
            case dual_blades:
                return dual_blades_plan(weapon, part, colour, book, frames_of_wear);
            case long_sword:
                return long_sword_plan(weapon, part, colour, book, frames_of_wear);
            case gunlance:
                return gunlance_plan(weapon, part, colour, book, frames_of_wear);
            default:
                return fight_plan(blade_chain(weapon, part, colour, book, frames_of_wear));
        }
    }
} // user_data
