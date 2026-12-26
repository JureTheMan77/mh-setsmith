//
// What a weapon does to a monster in five minutes of attacks.
//

#ifndef MHFU_APP_DAMAGE_RESULT_H
#define MHFU_APP_DAMAGE_RESULT_H

#include <cmath>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "damage_split.h"

namespace user_data {
    class damage_result {
    private:
        //// these fields cannot be changed
        damage_split damage;
        std::vector<std::string> moves;
        std::size_t part;
        int sharpenings;
        bool bounces;
        ////

    public:
        damage_result(const damage_split& damage, std::vector<std::string> moves, const std::size_t part, const int sharpenings, const bool bounces)
            : damage(damage), moves(std::move(moves)), part(part), sharpenings(sharpenings), bounces(bounces) {
        }

        [[nodiscard]] const damage_split& get_damage() const {
            return damage;
        }

        [[nodiscard]] int get_total() const {
            return static_cast<int>(std::lround(damage.get_total()));
        }

        // the best chain with the best colour, by the labels of the game data
        [[nodiscard]] const std::vector<std::string>& get_moves() const {
            return moves;
        }

        // the place of the part that takes the most
        [[nodiscard]] std::size_t get_part() const {
            return part;
        }

        [[nodiscard]] int get_sharpenings() const {
            return sharpenings;
        }

        // whether the part is too hard for the best colour
        [[nodiscard]] bool is_bouncing() const {
            return bounces;
        }
    };
} // user_data

#endif //MHFU_APP_DAMAGE_RESULT_H
