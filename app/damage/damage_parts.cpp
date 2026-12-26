#include "damage_parts.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <ranges>

namespace user_data {
    std::vector<damage_part> parts_of(const damage_result& result) {
        std::vector<damage_part> out;
        double sum = 0;
        int so_far = 0;
        for (std::size_t place = 0; place < damage_source_count; place++) {
            const auto source = static_cast<damage_source>(place);
            sum += result.get_damage().get(source);
            // the sums are rounded, not the parts
            const int now = static_cast<int>(std::lround(sum));
            if (now != so_far) {
                out.emplace_back(source, now - so_far);
            }
            so_far = now;
        }
        return out;
    }

    int total_of(const std::vector<damage_part>& parts) {
        return std::ranges::fold_left(parts | std::views::transform(&damage_part::get_amount), 0, std::plus{});
    }
} // user_data
