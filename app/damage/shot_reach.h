//
// How high above the ground the shots of a bow or a bowgun get.
//

#ifndef MHFU_APP_SHOT_REACH_H
#define MHFU_APP_SHOT_REACH_H

#include <vector>

#include "ammo.h"
#include "attacker.h"
#include "move_book.h"

namespace user_data {
    // as high as every arrow of the shot gets
    [[nodiscard]] int reach_of_arrows(const attacker& bow, int charge, const move_book& book);
    [[nodiscard]] int reach_of_ammo(const attacker& bowgun, const ammo& one);

    // of every shot of the weapon
    [[nodiscard]] std::vector<int> shot_reaches(const attacker& weapon, const move_book& book);
} // user_data

#endif //MHFU_APP_SHOT_REACH_H
