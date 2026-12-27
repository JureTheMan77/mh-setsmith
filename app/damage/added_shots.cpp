#include "added_shots.h"

#include <algorithm>
#include <array>

namespace user_data {
    namespace {
        struct added {
            int threshold;
            int first;
            int last;
        };

        // 0x088DA730: Normal, Pierce, Pellet, Crag and Clust S, the first level or all three
        constexpr std::array<added, 9> additions = {{{58, 0, 2}, {59, 3, 3}, {60, 3, 5}, {61, 6, 6}, {62, 6, 8}, {63, 9, 9}, {64, 9, 11}, {65, 12, 12}, {66, 12, 14}}};
    }

    bool adds_ammo(const std::set<int>& thresholds, const int ammo_id) {
        return std::ranges::any_of(additions, [&](const added& one) { return ammo_id >= one.first && ammo_id <= one.last && thresholds.contains(one.threshold); });
    }

    bool adds_ammo(const int threshold) {
        return std::ranges::contains(additions, threshold, &added::threshold);
    }
} // user_data
