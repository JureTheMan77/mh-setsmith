//
// A monster of a quest, the same ones together.
//

#ifndef MHFU_APP_QUEST_CREATURE_H
#define MHFU_APP_QUEST_CREATURE_H

#include <set>
#include <utility>

namespace user_data {
    class quest_creature {
    private:
        //// these fields cannot be changed
        int creature_id;
        int health;
        int count;
        std::set<int> areas; // of the map, 0 is the camp; not always the numbers on the map
        ////

    public:
        quest_creature(const int creature_id, const int health, const int count, std::set<int> areas)
            : creature_id(creature_id), health(health), count(count), areas(std::move(areas)) {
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
    };
} // user_data

#endif //MHFU_APP_QUEST_CREATURE_H
