//
// Damage by what it comes from. Raw damage counts more on a monster that lies, the other does not.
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
        std::array<double, damage_source_count> others{}; // of the amounts, all but the raw damage

    public:
        void add(const damage_source source, const double amount) {
            amounts.at(static_cast<std::size_t>(source)) += amount;
        }

        // of an element, a fire or a poison
        void add_other(const damage_source source, const double amount) {
            add(source, amount);
            others.at(static_cast<std::size_t>(source)) += amount;
        }

        // the other one so many times
        void add(const damage_split& other, const double times = 1) {
            for (std::size_t source = 0; source < amounts.size(); source++) {
                amounts.at(source) += other.amounts.at(source) * times;
                others.at(source) += other.others.at(source) * times;
            }
        }

        // negative when it takes away
        [[nodiscard]] double get(const damage_source source) const {
            return amounts.at(static_cast<std::size_t>(source));
        }

        // of the source
        [[nodiscard]] double get_other(const damage_source source) const {
            return others.at(static_cast<std::size_t>(source));
        }

        [[nodiscard]] double get_other() const {
            return std::ranges::fold_left(others, 0.0, std::plus{});
        }

        [[nodiscard]] double get_raw() const {
            return get_total() - get_other();
        }

        // the raw damage so many times
        [[nodiscard]] damage_split raised(const double times) const {
            damage_split out = *this;
            for (std::size_t source = 0; source < amounts.size(); source++) {
                out.amounts.at(source) = (amounts.at(source) - others.at(source)) * times + others.at(source);
            }
            return out;
        }

        [[nodiscard]] damage_split without(const damage_source source) const {
            damage_split out = *this;
            out.amounts.at(static_cast<std::size_t>(source)) = 0;
            out.others.at(static_cast<std::size_t>(source)) = 0;
            return out;
        }

        [[nodiscard]] double get_total() const {
            return std::ranges::fold_left(amounts, 0.0, std::plus{});
        }
    };
} // user_data

#endif //MHFU_APP_DAMAGE_SPLIT_H
