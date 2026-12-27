//
// The stamina of the hunter.
//

#ifndef MHFU_APP_STAMINA_H
#define MHFU_APP_STAMINA_H

#include "attacker.h"
#include "move_book.h"

namespace user_data {
    // what a frame takes with the skills: Runner spares some of them, Flat Footed takes some twice
    [[nodiscard]] double drained_stamina(const attacker& weapon, double each_frame, const move_book& book);
} // user_data

#endif //MHFU_APP_STAMINA_H
