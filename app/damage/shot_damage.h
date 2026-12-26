//
// The damage of one arrow or bullet, by the rules of the game.
//

#ifndef MHFU_APP_SHOT_DAMAGE_H
#define MHFU_APP_SHOT_DAMAGE_H

#include <cstddef>

#include "attacker.h"
#include "damage_split.h"
#include "move_book.h"
#include "shot_hit.h"
#include "target.h"
#include "target_part.h"

namespace user_data {
    // of a plain and a critical hit by their chances, the plain one is given to the source
    [[nodiscard]] damage_split shot_damage(const attacker& weapon, const target_part& part, const shot_hit& one, damage_source source, const move_book& book);

    // of a hit that lands anywhere
    [[nodiscard]] damage_split average_damage(const attacker& weapon, const target& monster, const shot_hit& one, damage_source source, const move_book& book);

    // the first hit on the part and the others on the average of all the parts
    [[nodiscard]] damage_split shot_damage(const attacker& weapon, const target& monster, std::size_t part, const shot_hit& one, int hits, damage_source source, const move_book& book);

    // what a skill adds to the shots of one kind: 0 Rapid and Normal, 1 Scatter and Pellet, 2 Pierce
    [[nodiscard]] double shot_skill(const attacker& weapon, int kind, const move_book& book);
} // user_data

#endif //MHFU_APP_SHOT_DAMAGE_H
