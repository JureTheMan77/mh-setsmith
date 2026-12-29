//
// The explosions of one shot, the hide of the monster does not matter to their power.
//

#ifndef MHFU_APP_BLAST_H
#define MHFU_APP_BLAST_H

#include <optional>

#include "bomb_flight.h"

namespace user_data {
    class blast {
    private:
        //// these fields cannot be changed
        int power;
        int fire;
        int count;
        double radius;
        int stun;
        std::optional<bomb_flight> bombs;
        ////

    public:
        blast(const int power, const int fire, const int count, const double radius, const int stun = 0, const std::optional<bomb_flight>& bombs = std::nullopt)
            : power(power), fire(fire), count(count), radius(radius), stun(stun), bombs(bombs) {
        }

        // of ammo that does not explode
        blast() : blast(0, 0, 0, 0) {
        }

        // of one of them
        [[nodiscard]] int get_power() const {
            return power;
        }

        [[nodiscard]] int get_fire() const {
            return fire;
        }

        // 0 for ammo that does not explode
        [[nodiscard]] int get_count() const {
            return count;
        }

        // of one of them before the part takes its share
        [[nodiscard]] int get_stun() const {
            return stun;
        }

        [[nodiscard]] double get_radius() const {
            return radius;
        }

        // how they fly off, empty when it explodes where the shot stops
        [[nodiscard]] const std::optional<bomb_flight>& get_bombs() const {
            return bombs;
        }

        // whether the best aims with both are the same
        [[nodiscard]] bool reaches_like(const blast& other) const {
            return (count > 0) == (other.count > 0) && radius == other.radius && bombs == other.bombs;
        }
    };
} // user_data

#endif //MHFU_APP_BLAST_H
