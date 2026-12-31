//
// One list of items a monster gives in one rank.
//

#ifndef MHFU_APP_CREATURE_GAIN_H
#define MHFU_APP_CREATURE_GAIN_H

#include <optional>
#include <utility>
#include <vector>

#include "chance_row.h"
#include "guide_rank.h"

namespace user_data {
    // in the order the reference lists them
    enum class gain_way { body, tail, back, feigned, dropped, capture, broken_part };

    class creature_gain {
    private:
        //// these fields cannot be changed
        gain_way way;
        guide_rank rank;
        int times; // it is carved, otherwise 1
        std::optional<int> part; // creature_part of a broken part
        int number; // of the breaks of the same part or of the dropped things, from 1; 0 for the only one
        std::vector<chance_row> rows;
        ////

    public:
        creature_gain(const gain_way way, const guide_rank rank, const int times, const std::optional<int> part, const int number, std::vector<chance_row> rows)
            : way(way), rank(rank), times(times), part(part), number(number), rows(std::move(rows)) {
        }

        [[nodiscard]] gain_way get_way() const {
            return way;
        }

        [[nodiscard]] guide_rank get_rank() const {
            return rank;
        }

        [[nodiscard]] int get_times() const {
            return times;
        }

        [[nodiscard]] std::optional<int> get_part() const {
            return part;
        }

        [[nodiscard]] int get_number() const {
            return number;
        }

        [[nodiscard]] const std::vector<chance_row>& get_rows() const {
            return rows;
        }
    };
} // user_data

#endif //MHFU_APP_CREATURE_GAIN_H
