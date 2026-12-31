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
        int times;
        ////

    public:
        route_way(const int from, const int to, const int times) : from(from), to(to), times(times) {
        }

        [[nodiscard]] int get_from() const {
            return from;
        }

        [[nodiscard]] int get_to() const {
            return to;
        }

        // how often it took this one, against the others of its route
        [[nodiscard]] int get_times() const {
            return times;
        }
    };
} // user_data

#endif //MHFU_APP_ROUTE_WAY_H
