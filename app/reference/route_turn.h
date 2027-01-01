//
// Where a monster may go from a stop of its way.
//

#ifndef MHFU_APP_ROUTE_TURN_H
#define MHFU_APP_ROUTE_TURN_H

#include <cstddef>

namespace user_data {
    class route_turn {
    private:
        //// these fields cannot be changed
        std::size_t to;
        double chance;
        ////

    public:
        route_turn(const std::size_t to, const double chance) : to(to), chance(chance) {
        }

        // the number of a stop in the same chain
        [[nodiscard]] std::size_t get_to() const {
            return to;
        }

        // all the turns of a stop are 1 together
        [[nodiscard]] double get_chance() const {
            return chance;
        }
    };
} // user_data

#endif //MHFU_APP_ROUTE_TURN_H
