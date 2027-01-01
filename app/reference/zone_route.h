//
// A way of a monster through a zone over all of its quests
//

#ifndef MHFU_APP_ZONE_ROUTE_H
#define MHFU_APP_ZONE_ROUTE_H

#include <set>
#include <utility>

#include "creature_route.h"
#include "guide_rank.h"

namespace user_data {
    class zone_route {
    private:
        //// these fields cannot be changed
        const creature_route* route; // of the book
        route_sleep sleep;
        std::set<int> ids;
        std::set<int> areas;
        std::set<guide_rank> ranks;
        ////

    public:
        zone_route(const creature_route* const route, const route_sleep& sleep, std::set<int> ids, std::set<int> areas, std::set<guide_rank> ranks) : route(route), sleep(sleep), ids(std::move(ids)), areas(std::move(areas)), ranks(std::move(ranks)) {
        }

        // nullptr until the monster is simulated
        [[nodiscard]] const creature_route* get_route() const {
            return route;
        }

        // known before the monster is simulated
        [[nodiscard]] const route_sleep& get_sleep() const {
            return sleep;
        }

        // for reference_book::route, those of the quests
        [[nodiscard]] const std::set<int>& get_ids() const {
            return ids;
        }

        // where it begins
        [[nodiscard]] const std::set<int>& get_areas() const {
            return areas;
        }

        // the usual ones
        [[nodiscard]] const std::set<guide_rank>& get_ranks() const {
            return ranks;
        }
    };
} // user_data

#endif //MHFU_APP_ZONE_ROUTE_H
