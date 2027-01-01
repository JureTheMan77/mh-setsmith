//
// A way of a monster from one area into the next.
//

#ifndef MHFU_APP_ROUTE_WAY_H
#define MHFU_APP_ROUTE_WAY_H

namespace user_data {
    class route_way {
    private:
        //// these fields cannot be changed
        int from;
        int to;
        double chance;
        ////

    public:
        route_way(const int from, const int to, const double chance) : from(from), to(to), chance(chance) {
        }

        [[nodiscard]] int get_from() const {
            return from;
        }

        [[nodiscard]] int get_to() const {
            return to;
        }

        // all the ways out of the same area are 1 together
        [[nodiscard]] double get_chance() const {
            return chance;
        }
    };
} // user_data

#endif //MHFU_APP_ROUTE_WAY_H
