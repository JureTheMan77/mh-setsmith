//
// The stamina of the hunter.
//

#ifndef MHFU_APP_STAMINA_H
#define MHFU_APP_STAMINA_H

#include "attacker.h"

namespace user_data {
    // what a frame takes with the skills: Runner spares every other, Flat Footed takes every fifth twice
    [[nodiscard]] double drained_stamina(const attacker& weapon, double each_frame);
} // user_data

#endif //MHFU_APP_STAMINA_H
