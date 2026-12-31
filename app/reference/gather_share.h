//
// How often the points of an area give an item, one way of gathering.
//

#ifndef MHFU_APP_GATHER_SHARE_H
#define MHFU_APP_GATHER_SHARE_H

#include <algorithm>

#include "gather_way.h"

namespace user_data {
    class gather_share {
    private:
        //// these fields cannot be changed
        int area;
        gather_way way;
        int item_id;
        int least; // of its points that give it, in percent
        int most;
        ////

    public:
        gather_share(const int area, const gather_way way, const int item_id, const int least, const int most)
            : area(area), way(way), item_id(item_id), least(least), most(most) {
        }

        [[nodiscard]] int get_area() const {
            return area;
        }

        [[nodiscard]] gather_way get_way() const {
            return way;
        }

        [[nodiscard]] int get_item_id() const {
            return item_id;
        }

        [[nodiscard]] int get_least() const {
            return least;
        }

        [[nodiscard]] int get_most() const {
            return most;
        }

        // with another point of the same
        [[nodiscard]] gather_share with(const int chance) const {
            return {area, way, item_id, std::min(least, chance), std::max(most, chance)};
        }

        [[nodiscard]] bool operator==(const gather_share&) const = default;
    };
} // user_data

#endif //MHFU_APP_GATHER_SHARE_H
