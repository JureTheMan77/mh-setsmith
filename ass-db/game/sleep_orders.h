//
// Where the program of a monster tells it to go to sleep by itself.
//

#ifndef MHFU_ASS_DB_SLEEP_ORDERS_H
#define MHFU_ASS_DB_SLEEP_ORDERS_H

#include <functional>
#include <map>
#include <optional>
#include <set>
#include <vector>

#include "monster_program.h"

namespace game {
    // one of the places a kind knows in every room
    struct program_point {
        int list;
        int number;

        bool operator==(const program_point&) const = default;
    };

    struct sleep_order {
        std::optional<int> room; // nothing when it sleeps wherever it is
        std::optional<program_point> bed; // where it goes in the room before, nothing when it stays where it came in

        bool operator==(const sleep_order&) const = default;
    };

    // what the program asks about a monster that flees
    struct program_answers {
        std::map<int, int> known; // by the code of the question, every branch of another one counts
        std::set<int> sleeps; // the actions that put it to sleep
        std::function<int(int kind)> family_of;
        std::function<int(int room)> room_of; // the same room at the time of day of the map
    };

    [[nodiscard]] std::vector<sleep_order> sleep_orders(const monster_program& program, const program_answers& answers);
}

#endif //MHFU_ASS_DB_SLEEP_ORDERS_H
