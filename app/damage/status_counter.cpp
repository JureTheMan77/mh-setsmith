#include "status_counter.h"

#include <algorithm>
#include <cmath>

namespace user_data {
    status_counter::status_counter(const double threshold, const int drain_frames, const int drain, const int growth, const int most_growths)
        : first(threshold), drain_frames(drain_frames), drain(drain), growth(growth), most_growths(most_growths) {
    }

    // every dose holds the drain back for drain_frames
    double status_counter::kept_of(const dose_rate& doses) const {
        if (is_immune() || doses.value <= 0) {
            return 0;
        }
        const double drained = drain_frames > 0 && doses.gap > 0 ? drain * std::floor(doses.gap / drain_frames) / doses.gap : 0;
        return std::max(doses.value - drained, 0.0);
    }

    void status_counter::give(const double amount) {
        built += amount;
    }

    void status_counter::give_below(const double amount) {
        built = std::min(built + amount, std::max(built, get_threshold() - 1));
    }

    void status_counter::grow() {
        growths = std::min(growths + 1, most_growths);
    }

    void status_counter::restart() {
        built = 0;
        growths = 0;
    }
} // user_data
