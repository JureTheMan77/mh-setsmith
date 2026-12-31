//
// A monster of a zone and where it starts.
//

#ifndef MHFU_APP_ZONE_CREATURE_H
#define MHFU_APP_ZONE_CREATURE_H

#include <optional>

#include "guide_rank.h"
#include "picture_spot.h"

namespace user_data {
    class zone_creature {
    private:
        //// these fields cannot be changed
        int creature_id;
        guide_rank rank;
        int area;
        std::optional<picture_spot> spot;
        ////

    public:
        zone_creature(const int creature_id, const guide_rank rank, const int area, const std::optional<picture_spot>& spot)
            : creature_id(creature_id), rank(rank), area(area), spot(spot) {
        }

        [[nodiscard]] int get_creature_id() const {
            return creature_id;
        }

        [[nodiscard]] guide_rank get_rank() const {
            return rank;
        }

        [[nodiscard]] int get_area() const {
            return area;
        }

        // nothing where the picture does not show the area
        [[nodiscard]] const std::optional<picture_spot>& get_spot() const {
            return spot;
        }
    };
} // user_data

#endif //MHFU_APP_ZONE_CREATURE_H
