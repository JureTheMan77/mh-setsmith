//
// What can follow a move and when.
//

#ifndef MHFU_APP_MOVE_NEXT_H
#define MHFU_APP_MOVE_NEXT_H

#include <cstddef>

namespace user_data {
    class move_next {
    private:
        //// these fields cannot be changed
        std::size_t to;
        int at;
        int charge;
        int spirit_from;
        int spirit_to;
        ////

    public:
        move_next(const std::size_t to, const int at, const int charge, const int spirit_from, const int spirit_to)
            : to(to), at(at), charge(charge), spirit_from(spirit_from), spirit_to(spirit_to) {
        }

        // the place of the move among those of its class
        [[nodiscard]] std::size_t get_to() const {
            return to;
        }

        // units from the start of the move, 60 in a second
        [[nodiscard]] int get_at() const {
            return at;
        }

        // frames of charging from get_at, 30 in a second, Focus shortens them
        [[nodiscard]] int get_charge() const {
            return charge;
        }

        // the spirit gauge it needs, both included
        [[nodiscard]] int get_spirit_from() const {
            return spirit_from;
        }

        [[nodiscard]] int get_spirit_to() const {
            return spirit_to;
        }
    };
} // user_data

#endif //MHFU_APP_MOVE_NEXT_H
