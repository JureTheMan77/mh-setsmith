//
// When a monster gets angry and what it changes. Times are frames, 30 in a second.
//

#ifndef MHFU_APP_MONSTER_RAGE_H
#define MHFU_APP_MONSTER_RAGE_H

#include <algorithm>
#include <array>
#include <cstddef>

namespace user_data {
    class monster_rage {
    public:
        static constexpr std::size_t steps = 10; // of its health

        using factor_list = std::array<double, steps + 1>;

    private:
        //// these fields cannot be changed
        int threshold;
        int length;
        double defence;
        factor_list factors;
        double attack;
        ////

    public:
        monster_rage(const int threshold, const int length, const double defence, const factor_list& factors, const double attack = 1)
            : threshold(threshold), length(length), defence(defence), factors(factors), attack(attack) {
        }

        // times the might of its attacks while it is angry
        [[nodiscard]] double get_attack() const {
            return attack;
        }

        [[nodiscard]] int get_threshold() const {
            return threshold;
        }

        [[nodiscard]] int get_length() const {
            return length;
        }

        // the part of every hit that counts while it is angry
        [[nodiscard]] double get_defence() const {
            return defence;
        }

        // of the damage that counts towards the threshold: 0 at full health, then a step for every tenth that is gone
        [[nodiscard]] double get_factor(const std::size_t step) const {
            return factors.at(std::min(step, steps));
        }
    };
} // user_data

#endif //MHFU_APP_MONSTER_RAGE_H
