//
// Five minutes of a bowgun: the ammo that does the most in its time until there is none, then the next one.
//

#ifndef MHFU_APP_BOWGUN_SHOTS_H
#define MHFU_APP_BOWGUN_SHOTS_H

#include <cstddef>
#include <optional>

#include "attacker.h"
#include "damage_result.h"
#include "move_book.h"
#include "target.h"

namespace user_data {
    // nothing when no shot can hit the part first or gets as high as it begins
    [[nodiscard]] std::optional<damage_result> bowgun_shots(const attacker& weapon, const target& monster, std::size_t part, const move_book& book, int low = 0);
} // user_data

#endif //MHFU_APP_BOWGUN_SHOTS_H
