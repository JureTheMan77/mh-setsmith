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
        ////

    public:
        explicit shot_aim(std::vector<aimed_hits> hits, std::map<std::size_t, double> blast = {}) : hits(std::move(hits)), blast(std::move(blast)) {
        }

        [[nodiscard]] const std::vector<aimed_hits>& get_hits() const {
            return hits;
        }

        // the parts an explosion where the shot stops reaches, by how often, empty when it does not explode
        [[nodiscard]] const std::map<std::size_t, double>& get_blast() const {
            return blast;
        }
    };
} // user_data

#endif //MHFU_APP_SHOT_AIM_H
