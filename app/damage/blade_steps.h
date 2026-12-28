//
// The moves of a blade as steps with their damage, time and wear on a part of the monster.
//

#ifndef MHFU_APP_BLADE_STEPS_H
#define MHFU_APP_BLADE_STEPS_H

#include <cstddef>
#include <vector>

#include "attacker.h"
#include "chain.h"
#include "move_book.h"
#include "move_edge.h"
#include "stance.h"
#include "swing.h"
#include "target_part.h"

namespace user_data {
    // from and to are places among the moves of the class, the colour is 0 red to 6 purple
    [[nodiscard]] std::vector<move_edge> blade_steps(const attacker& weapon, const target_part& part, int colour, const move_book& book, stance how = stance::plain);

    // a hit of the move as this weapon makes it
    [[nodiscard]] swing swing_of(const attacker& weapon, const weapon_move& one, std::size_t index, const move_book& book, stance how);

    // the steps of a circle together, a place above the number of moves is the same move with other shells
    [[nodiscard]] chain chain_of(std::vector<std::size_t> circle, const std::vector<move_edge>& steps, const std::vector<weapon_move>& moves);
} // user_data

#endif //MHFU_APP_BLADE_STEPS_H
