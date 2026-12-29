#include "damage_parts.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <ranges>
#include <string>

namespace user_data {
    namespace {
        // what is told by its name
        struct named_shots {
            std::string name;
            double count;
            double amount;
        };

        // of one source, every name once
        std::vector<named_shots> shots_of(const damage_result& result, const damage_source source) {
            std::vector<named_shots> out;
            for (const fired_shots& one : result.get_shots()) {
                if (one.get_name().empty()) {
                    continue;
                }
                auto found = std::ranges::find(out, one.get_name(), &named_shots::name);
                if (found == out.end()) {
                    found = out.insert(out.end(), {one.get_name(), 0, 0});
                }
                found->count += one.get_count();
                found->amount += one.get_damage().get(source);
            }
            return out;
        }
    }

    std::vector<damage_part> parts_of(const damage_result& result) {
        constexpr double minute = 60 * 30;
        std::vector<damage_part> out;
        double sum = 0;
        int so_far = 0;
        // the sums are rounded, not the parts
        const auto add = [&](const damage_source source, const double amount, const std::string& name = {}, const int count = 0) {
            sum += amount;
            const int now = static_cast<int>(std::lround(sum * minute / result.get_frames()));
            if (now != so_far || count > 0) {
                out.emplace_back(source, now - so_far, name, count);
            }
            so_far = now;
        };
        // only a bow has arrows, its shots are named by the coating
        const bool bow = result.get_damage().get(damage_source::arrows) > 0;
        for (std::size_t place = 0; place < damage_source_count; place++) {
            const auto source = static_cast<damage_source>(place);
            const std::vector<named_shots> shots = source == (bow ? damage_source::coatings : damage_source::ammo) ? shots_of(result, source) : std::vector<named_shots>{};
            if (shots.empty()) {
                add(source, result.get_damage().get(source));
            }
            for (const named_shots& one : shots) {
                const int count = static_cast<int>(std::lround(one.count));
                add(source, one.amount, one.name, one.amount != 0 ? std::max(1, count) : count);
            }
        }
        return out;
    }

    int total_of(const std::vector<damage_part>& parts) {
        return std::ranges::fold_left(parts | std::views::transform(&damage_part::get_amount), 0, std::plus{});
    }
} // user_data
