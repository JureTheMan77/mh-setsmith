//
// What a monster is weak to, by the highest share of its parts.
//

#ifndef MHFU_APP_WEAK_ELEMENTS_H
#define MHFU_APP_WEAK_ELEMENTS_H

#include <utility>
#include <vector>

#include "creature_part.h"
#include "search_session/weapon_attribute.h"

namespace user_data {
    // all five from the highest share down, equal ones in the order of weapon_attribute
    [[nodiscard]] std::vector<std::pair<weapon_attribute, int>> elements_by_weakness(const std::vector<creature_part>& parts);

    // the ones with the highest share, none when no element does anything
    [[nodiscard]] std::vector<weapon_attribute> weakest_elements(const std::vector<creature_part>& parts);
} // user_data

#endif //MHFU_APP_WEAK_ELEMENTS_H
