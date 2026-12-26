//
// The best chain of a blade that needs nothing but time: no gauge, no shells and no stamina.
//

#ifndef MHFU_APP_BLADE_CHAIN_H
#define MHFU_APP_BLADE_CHAIN_H

#include "attacker.h"
#include "chain.h"
#include "move_book.h"
#include "target_part.h"

namespace user_data {
    // the colour is 0 red to 6 purple, every unit of wear costs so many frames of sharpening
    [[nodiscard]] chain blade_chain(const attacker& weapon, const target_part& part, int colour, const move_book& book, double frames_of_wear = 0);
} // user_data

#endif //MHFU_APP_BLADE_CHAIN_H
