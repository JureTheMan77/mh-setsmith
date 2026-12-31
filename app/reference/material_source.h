//
// One place an item comes from.
//

#ifndef MHFU_APP_MATERIAL_SOURCE_H
#define MHFU_APP_MATERIAL_SOURCE_H

#include <optional>

#include "guide_rank.h"
#include "reference_subject.h"
#include "source_way.h"

namespace user_data {
    class material_source {
    private:
        //// these fields cannot be changed
        source_way way;
        reference_subject from;
        std::optional<guide_rank> rank;
        int amount;
        std::optional<int> chance;
        int detail;
        ////

    public:
        material_source(const source_way way, const reference_subject& from, const std::optional<guide_rank> rank, const int amount, const std::optional<int> chance, const int detail)
            : way(way), from(from), rank(rank), amount(amount), chance(chance), detail(detail) {
        }

        [[nodiscard]] source_way get_way() const {
            return way;
        }

        [[nodiscard]] const reference_subject& get_from() const {
            return from;
        }

        [[nodiscard]] std::optional<guide_rank> get_rank() const {
            return rank;
        }

        // zero for what is sold and where nobody knows
        [[nodiscard]] int get_amount() const {
            return amount;
        }

        // in percent, nothing where it is no chance and where it is a range
        [[nodiscard]] std::optional<int> get_chance() const {
            return chance;
        }

        // by the way: the number of the reward of the quest, of the gain of the monster, of the row of the shop or of the gift, the place of Trenya or of the farm
        [[nodiscard]] int get_detail() const {
            return detail;
        }

        [[nodiscard]] bool operator==(const material_source&) const = default;
    };
} // user_data

#endif //MHFU_APP_MATERIAL_SOURCE_H
