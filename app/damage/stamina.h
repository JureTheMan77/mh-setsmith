//
// The stamina of the hunter.
//

#ifndef MHFU_APP_STAMINA_H
#define MHFU_APP_STAMINA_H

#include "attacker.h"
#include "move_book.h"

namespace user_data {
    // what a frame takes with the skills: Runner spares some of them, Flat Footed takes some twice
    // of a dodge with the skills, below 0
    [[nodiscard]] int stamina_of_dodge(const attacker& weapon, const move_book& book);

    [[nodiscard]] double drained_stamina(const attacker& weapon, double each_frame, const move_book& book);
} // user_data

#endif //MHFU_APP_STAMINA_H
