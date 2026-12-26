//
// Damage by what it comes from.
//

#ifndef MHFU_APP_DAMAGE_SPLIT_H
#define MHFU_APP_DAMAGE_SPLIT_H

#include <array>
#include <cstddef>
#include <functional>
#include <algorithm>

#include "damage_source.h"

namespace user_data {
    class damage_split {
    private:
        std::array<double, damage_source_count> amounts{};

    public:
        void add(const damage_source source, const double amount) {
            amounts.at(static_cast<std::size_t>(source)) += amount;
        }

        // the other one so many times
        void add(const damage_split& other, const double times = 1) {
            for (std::size_t source = 0; source < amounts.size(); source++) {
                amounts.at(source) += other.amounts.at(source) * times;
            }
        }

        // negative when it takes away
        [[nodiscard]] double get(const damage_source source) const {
            return amounts.at(static_cast<std::size_t>(source));
        }

        [[nodiscard]] double get_total() const {
            return std::ranges::fold_left(amounts, 0.0, std::plus{});
        }
    };
} // user_data

#endif //MHFU_APP_DAMAGE_SPLIT_H
