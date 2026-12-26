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
        bool bounces;
        ////

    public:
        chain(std::vector<std::string> moves, const double frames, const damage_split& damage, const double wear, const bool bounces)
            : moves(std::move(moves)), frames(frames), damage(damage), wear(wear), bounces(bounces) {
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

        // whether a part too hard for the blade stops one of the moves
        [[nodiscard]] bool is_bouncing() const {
            return bounces;
        }
    };
} // user_data

#endif //MHFU_APP_CHAIN_H
