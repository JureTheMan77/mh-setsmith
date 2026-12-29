//
// Where the bombs of Clust S come down around a monster.
//

#ifndef MHFU_APP_BOMB_LANDING_H
#define MHFU_APP_BOMB_LANDING_H

#include <cstddef>
#include <map>
#include <vector>

#include "body_sphere.h"
#include "bomb_flight.h"
#include "point.h"

namespace user_data {
    // of all bombs
    struct bomb_share {
        std::map<std::size_t, double> touched; // by part
        double from_ground = 0; // those that explode there and still reach the monster
    };

    // the bombs with one chance in the four directions they can take, from where the shot hit
    [[nodiscard]] bomb_share land_bombs(const bomb_flight& bomb, double blast_radius, const std::vector<body_sphere>& body, const point& from, double chance);
} // user_data

#endif //MHFU_APP_BOMB_LANDING_H
