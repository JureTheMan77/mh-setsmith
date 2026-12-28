//
// The best chain of a blade that needs nothing but time: no gauge, no shells and no stamina.
//

#ifndef MHFU_APP_BLADE_CHAIN_H
#define MHFU_APP_BLADE_CHAIN_H

#include "chain.h"
#include "step_book.h"

namespace user_data {
    // the colour is 0 red to 6 purple, every unit of wear costs so many frames of sharpening
    [[nodiscard]] chain blade_chain(const step_book& known, int colour, double frames_of_wear = 0);
} // user_data

#endif //MHFU_APP_BLADE_CHAIN_H
