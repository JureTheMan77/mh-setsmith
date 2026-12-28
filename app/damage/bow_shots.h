//
// The shots of a bow: the charge that does the most, the stamina it takes and the coatings.
//

#ifndef MHFU_APP_BOW_SHOTS_H
#define MHFU_APP_BOW_SHOTS_H

#include <vector>

#include "attacker.h"
#include "move_book.h"
#include "shooter.h"
#include "target.h"
#include "target_choice.h"

namespace user_data {
    // all of them outlive it
    [[nodiscard]] shooter bow_shots(const attacker& weapon, const target& monster, const std::vector<aim_option>& options, const move_book& book);
} // user_data

#endif //MHFU_APP_BOW_SHOTS_H
