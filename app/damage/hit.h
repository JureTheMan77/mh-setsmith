//
// The damage of one hit with a blade, by the rules of the game.
//

#ifndef MHFU_APP_HIT_H
#define MHFU_APP_HIT_H

#include "attacker.h"
#include "damage_split.h"
#include "move_book.h"
#include "swing.h"
#include "target_part.h"

namespace user_data {
    // the game adds this without any skill, but only to an affinity above 0; the colour is 0 red to 6 purple
    [[nodiscard]] int affinity_from_colour(int colour, int affinity);

    // how well the blade cuts the part, 1 is all of the power
    [[nodiscard]] double effect_of(const attacker& weapon, const target_part& part, const swing& one, int colour, const move_book& book);

    // the part is too hard for the blade
    [[nodiscard]] bool bounces(const attacker& weapon, double effect, const move_book& book);

    // of a plain and a critical hit by their chances
    [[nodiscard]] damage_split hit_damage(const attacker& weapon, const target_part& part, const swing& one, int colour, const move_book& book);
} // user_data

#endif //MHFU_APP_HIT_H
