//
// The way of a monster of a quest through its zone
//

#ifndef MHFU_APP_QUEST_ROUTE_H
#define MHFU_APP_QUEST_ROUTE_H

#include <set>
#include <utility>

namespace user_data {
    class quest_route {
    private:
        //// these fields cannot be changed
        int id;
        std::set<int> areas;
        ////

    public:
        quest_route(const int id, std::set<int> areas) : id(id), areas(std::move(areas)) {
        }

        // for reference_book::route
        [[nodiscard]] int get_id() const {
            return id;
        }

        // where the monster is when the quest begins
        [[nodiscard]] const std::set<int>& get_areas() const {
            return areas;
        }
    };
} // user_data

#endif //MHFU_APP_QUEST_ROUTE_H
