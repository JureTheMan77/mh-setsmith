#include "damage_parts.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <ranges>
#include <string>

namespace user_data {
    std::vector<damage_part> parts_of(const damage_result& result) {
        std::vector<damage_part> out;
        double sum = 0;
        int so_far = 0;
        // the sums are rounded, not the parts
        const auto add = [&](const damage_source source, const double amount, const std::string& name = {}, const int count = 0) {
            sum += amount;
            const int now = static_cast<int>(std::lround(sum));
            if (now != so_far) {
                out.emplace_back(source, now - so_far, name, count);
            }
            so_far = now;
        };
        for (std::size_t place = 0; place < damage_source_count; place++) {
            const auto source = static_cast<damage_source>(place);
            if (source != damage_source::ammo) {
                add(source, result.get_damage().get(source));
                continue;
            }
            for (const fired_shots& one : result.get_shots()) {
                add(source, one.get_damage().get(source), one.get_name(), std::max(1, static_cast<int>(std::lround(one.get_count()))));
            }
        }
        return out;
    }

    int total_of(const std::vector<damage_part>& parts) {
        return std::ranges::fold_left(parts | std::views::transform(&damage_part::get_amount), 0, std::plus{});
    }
} // user_data
