//
// The shots of a bowgun: the ammo that does the most in its time until there is none, then the next one.
//

#ifndef MHFU_APP_BOWGUN_SHOTS_H
#define MHFU_APP_BOWGUN_SHOTS_H

#include <vector>

#include "attacker.h"
#include "move_book.h"
#include "shooter.h"
#include "target.h"
#include "target_choice.h"

namespace user_data {
    // all of them outlive it
    [[nodiscard]] shooter bowgun_shots(const attacker& weapon, const target& monster, const std::vector<aim_option>& options, const move_book& book);
} // user_data

#endif //MHFU_APP_BOWGUN_SHOTS_H
