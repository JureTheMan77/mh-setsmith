//
// What a blade does to a part in a frame, with the statuses it gives.
//

#ifndef MHFU_APP_BLADE_RATES_H
#define MHFU_APP_BLADE_RATES_H

#include "attacker.h"
#include "damage_split.h"
#include "option_rates.h"

namespace user_data {
    // of so many hits in the frames, stun is what the part lets through of them
    [[nodiscard]] option_rates blade_rates(const attacker& weapon, const damage_split& damage, double hits, double stun, double frames);

    // every so many hits give their status once, of two swords only the one that has it
    [[nodiscard]] double hits_of_dose(const attacker& weapon);
} // user_data

#endif //MHFU_APP_BLADE_RATES_H
