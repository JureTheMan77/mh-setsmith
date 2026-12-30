//
// A step of a chain of attacks: a move up to the moment the next one starts.
//

#ifndef MHFU_APP_MOVE_EDGE_H
#define MHFU_APP_MOVE_EDGE_H

#include <cstddef>

#include "damage_split.h"

namespace user_data {
    class move_edge {
    private:
        //// these fields cannot be changed
        std::size_t from;
        std::size_t to;
        double frames;
        damage_split damage;
        double wear;
        double gauge;
        double hits;
        double stun;
        ////

    public:
        move_edge(const std::size_t from, const std::size_t to, const double frames, const damage_split& damage, const double wear, const double gauge = 0, const double hits = 0, const double stun = 0)
            : from(from), to(to), frames(frames), damage(damage), wear(wear), gauge(gauge), hits(hits), stun(stun) {
        }

        [[nodiscard]] move_edge with_damage(const damage_split& other) const {
            move_edge out = *this;
            out.damage = other;
            return out;
        }

        [[nodiscard]] std::size_t get_from() const {
            return from;
        }

        [[nodiscard]] std::size_t get_to() const {
            return to;
        }

        // 30 in a second
        [[nodiscard]] double get_frames() const {
            return frames;
        }

        [[nodiscard]] const damage_split& get_damage() const {
            return damage;
        }

        // of the sharpness
        [[nodiscard]] double get_wear() const {
            return wear;
        }

        // what it adds to the stamina or the spirit gauge, below 0 what it takes
        [[nodiscard]] double get_gauge() const {
            return gauge;
        }

        // with the blade
        [[nodiscard]] double get_hits() const {
            return hits;
        }

        // that the part lets through
        [[nodiscard]] double get_stun() const {
            return stun;
        }
    };
} // user_data

#endif //MHFU_APP_MOVE_EDGE_H
