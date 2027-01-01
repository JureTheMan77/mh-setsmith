//
// A monster of a quest, the same ones together.
//

#ifndef MHFU_APP_QUEST_CREATURE_H
#define MHFU_APP_QUEST_CREATURE_H

#include <set>
#include <utility>
#include <vector>

#include "quest_route.h"

namespace user_data {
    class quest_creature {
    private:
        //// these fields cannot be changed
        int creature_id;
        int health;
        int count;
        std::set<int> areas; // of the map, 0 is the camp; not always the numbers on the map
        std::vector<quest_route> routes;
        ////

    public:
        quest_creature(const int creature_id, const int health, const int count, std::set<int> areas, std::vector<quest_route> routes)
            : creature_id(creature_id), health(health), count(count), areas(std::move(areas)), routes(std::move(routes)) {
        }

        [[nodiscard]] int get_creature_id() const {
            return creature_id;
        }

        [[nodiscard]] int get_health() const {
            return health;
        }

        [[nodiscard]] int get_count() const {
            return count;
        }

        [[nodiscard]] const std::set<int>& get_areas() const {
            return areas;
        }

        // empty for a small one and in a zone with one area
        [[nodiscard]] const std::vector<quest_route>& get_routes() const {
            return routes;
        }
    };
} // user_data

#endif //MHFU_APP_QUEST_CREATURE_H
