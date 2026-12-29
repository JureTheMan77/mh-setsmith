//
// How often a shot hits without a monster to aim at: its damage to an ordinary monster of the game, counted in hits on the softest part.
//

#ifndef MHFU_APP_USUAL_HITS_H
#define MHFU_APP_USUAL_HITS_H

#include "ammo.h"

namespace user_data {
    // the median of all monsters, a few giants take far more; a shot that goes through soon leaves the softest part
    [[nodiscard]] double usual_hits_of(const ammo& one);

    // the share of the damage all arrows of the shot would do there
    [[nodiscard]] double usual_share_of_arrows(int shot_kind);
} // user_data

#endif //MHFU_APP_USUAL_HITS_H
