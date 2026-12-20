#include "goal_progress.h"

#include <algorithm>

namespace user_data {
    int goal_progress::get_owned_count() const {
        return static_cast<int>(std::ranges::count(pieces_owned, true));
    }

    goal_progress progress_of(const set_cost& cost) {
        std::array<bool, 5> pieces{};
        std::size_t piece = 0;
        std::optional<bool> weapon;
        bool done = true;
        for (const cost_row& row : cost.get_rows()) {
            switch (row.get_kind()) {
            case cost_row_kind::piece:
                if (piece < pieces.size()) {
                    pieces.at(piece++) = row.is_owned();
                }
                done = done && row.is_owned();
                break;
            case cost_row_kind::decoration:
                done = done && row.get_have() >= row.get_need();
                break;
            case cost_row_kind::weapon:
                weapon = row.is_owned();
                done = done && row.is_owned();
                break;
            }
        }
        const bool unknown = cost.has_unknown(cost_row_kind::piece) || cost.has_unknown(cost_row_kind::decoration) || cost.has_unknown(cost_row_kind::weapon);
        return {pieces, weapon, cost.get_total_price(), unknown, done};
    }
} // user_data
