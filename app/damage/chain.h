//
// A chain of attacks that is repeated, with what it does each time.
//

#ifndef MHFU_APP_CHAIN_H
#define MHFU_APP_CHAIN_H

#include <string>
#include <utility>
#include <vector>

#include "damage_split.h"

namespace user_data {
    class chain {
    private:
        //// these fields cannot be changed
        std::vector<std::string> moves;
        double frames;
        damage_split damage;
        double wear;
        double gauge;
        bool bounces;
        double hits;
        double stun;
        ////

    public:
        chain(std::vector<std::string> moves, const double frames, const damage_split& damage, const double wear, const double gauge, const bool bounces, const double hits = 0, const double stun = 0)
            : moves(std::move(moves)), frames(frames), damage(damage), wear(wear), gauge(gauge), bounces(bounces), hits(hits), stun(stun) {
        }

        // the labels in the order they are made
        [[nodiscard]] const std::vector<std::string>& get_moves() const {
            return moves;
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

        // whether a part too hard for the blade stops one of the moves
        [[nodiscard]] bool is_bouncing() const {
            return bounces;
        }

        // with the blade
        [[nodiscard]] double get_hits() const {
            return hits;
        }

        // that the part lets through
        [[nodiscard]] double get_stun() const {
            return stun;
        }

        [[nodiscard]] chain with_damage(const damage_split& other) const {
            return {moves, frames, other, wear, gauge, bounces, hits, stun};
        }

        [[nodiscard]] chain repeated(const double times) const {
            damage_split sum;
            sum.add(damage, times);
            return {moves, frames * times, sum, wear * times, gauge * times, bounces, hits * times, stun * times};
        }

        // this one and then the other
        [[nodiscard]] chain followed_by(const chain& other) const {
            std::vector<std::string> all = moves;
            all.append_range(other.moves);
            damage_split sum = damage;
            sum.add(other.damage);
            return {std::move(all), frames + other.frames, sum, wear + other.wear, gauge + other.gauge, bounces || other.bounces, hits + other.hits, stun + other.stun};
        }

        // damage in a frame when every unit of wear costs so many frames more
        [[nodiscard]] double get_rate(const double frames_of_wear = 0) const {
            return damage.get_total() / (frames + wear * frames_of_wear);
        }
    };
} // user_data

#endif //MHFU_APP_CHAIN_H
