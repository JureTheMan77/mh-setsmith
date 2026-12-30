//
// How ammo and arrows fly out of a weapon.
//

#ifndef MHFU_APP_SHOT_FLIGHT_H
#define MHFU_APP_SHOT_FLIGHT_H

#include "ammo.h"
#include "arrow.h"
#include "flight.h"
#include "move_book.h"
#include "search_session/bowgun_stats.h"
#include "shell_deviation.h"

namespace user_data {
    [[nodiscard]] flight ammo_flight(const ammo& one, const bowgun_stats& gun);
    [[nodiscard]] flight arrow_flight(const arrow& one, int charge, shell_deviation deviation, const move_book& book);

    // how high it gets on average when shot from the ground as steep as a hunter aims
    [[nodiscard]] int reach_of(const flight& one);
} // user_data

#endif //MHFU_APP_SHOT_FLIGHT_H
