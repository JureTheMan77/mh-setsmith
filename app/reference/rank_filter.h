//
// The rank the user looks at in the reference.
//

#ifndef MHFU_APP_RANK_FILTER_H
#define MHFU_APP_RANK_FILTER_H

#include <optional>

#include "guide_rank.h"

namespace user_data {
    enum class rank_filter { all, low, high, g, treasure, training };

    // whether the choice shows a row, one without a rank always
    [[nodiscard]] constexpr bool shows(const rank_filter filter, const std::optional<guide_rank> rank) {
        if (!rank) {
            return true;
        }
        switch (filter) {
            case rank_filter::all: return true;
            case rank_filter::low: return *rank == guide_rank::first || *rank == guide_rank::low;
            case rank_filter::high: return *rank == guide_rank::high;
            case rank_filter::g: return *rank == guide_rank::g;
            case rank_filter::treasure: return *rank == guide_rank::treasure;
            case rank_filter::training: return *rank == guide_rank::training;
        }
        return true;
    }
} // user_data

#endif //MHFU_APP_RANK_FILTER_H
