//
// Five minutes of a bow: the charge that does the most, the stamina it takes and the coatings.
//

#ifndef MHFU_APP_BOW_SHOTS_H
#define MHFU_APP_BOW_SHOTS_H

#include <cstddef>
#include <optional>

#include "attacker.h"
#include "damage_result.h"
#include "move_book.h"
#include "target.h"

namespace user_data {
    // nothing when no shot can hit the part first or gets as high as it begins
    [[nodiscard]] std::optional<damage_result> bow_shots(const attacker& weapon, const target& monster, std::size_t part, const move_book& book, int low = 0);
} // user_data

#endif //MHFU_APP_BOW_SHOTS_H
