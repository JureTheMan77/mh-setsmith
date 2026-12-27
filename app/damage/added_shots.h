//
// The ammo and coatings a skill adds to a weapon that does not take them itself.
//

#ifndef MHFU_APP_ADDED_SHOTS_H
#define MHFU_APP_ADDED_SHOTS_H

#include <set>

namespace user_data {
    // whether one of the thresholds makes every bowgun load this ammo, an id of AMMO
    [[nodiscard]] bool adds_ammo(const std::set<int>& thresholds, int ammo_id);

    // whether the threshold adds any ammo
    [[nodiscard]] bool adds_ammo(int threshold);
} // user_data

#endif //MHFU_APP_ADDED_SHOTS_H
