//
// Where the hits of one shot land when it is aimed well at a part.
//

#ifndef MHFU_APP_SHOT_AIM_H
#define MHFU_APP_SHOT_AIM_H

#include <cstddef>
#include <map>
#include <utility>
#include <vector>

#include "aimed_hits.h"

namespace user_data {
    class shot_aim {
    private:
        //// these fields cannot be changed
        std::vector<aimed_hits> hits;
        std::map<std::size_t, double> blast;
        double from_ground;
        ////

    public:
        explicit shot_aim(std::vector<aimed_hits> hits, std::map<std::size_t, double> blast = {}, const double from_ground = 0) : hits(std::move(hits)), blast(std::move(blast)), from_ground(from_ground) {
        }

        [[nodiscard]] const std::vector<aimed_hits>& get_hits() const {
            return hits;
        }

        // the parts an explosion where the shot stops reaches or its bombs touch, by how often, empty also for bombs that only reach from the ground
        [[nodiscard]] const std::map<std::size_t, double>& get_blast() const {
            return blast;
        }

        // the share of the bombs that reach the monster from the ground, without their fire
        [[nodiscard]] double get_from_ground() const {
            return from_ground;
        }
    };
} // user_data

#endif //MHFU_APP_SHOT_AIM_H
