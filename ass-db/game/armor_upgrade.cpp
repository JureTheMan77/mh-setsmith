#include "game_data.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string>

namespace {
    // float32 multiply and add as two roundings, the way the PSP does them, never fused
    std::uint32_t step_price(const std::uint32_t price, const game::upgrade_class& upgrade_class) {
        const float product = static_cast<float>(static_cast<double>(static_cast<float>(price)) * static_cast<double>(upgrade_class.factor));
        const float sum = static_cast<float>(static_cast<double>(product) + static_cast<double>(upgrade_class.base));
        // the game converts to an unsigned price (0x0885f244), a NaN fails both comparisons
        if (!(sum >= 0.0f && sum < 4294967296.0f)) {
            throw std::invalid_argument(std::format("an upgrade step would cost {}", sum));
        }
        return static_cast<std::uint32_t>(std::trunc(sum));
    }
}

std::vector<game::upgrade_step> game::upgrade_steps(const std::uint32_t price, const std::array<int, 7>& thresholds, const std::array<upgrade_class, 7>& classes) {
    // the game has no record where they fall, the seventh included
    if (!std::is_sorted(thresholds.begin(), thresholds.end())) {
        throw std::invalid_argument("the upgrade thresholds fall");
    }
    const int plain = *std::max_element(thresholds.begin(), thresholds.begin() + 6);
    const int highest = std::max(plain, thresholds.at(6));
    std::vector<upgrade_step> out;
    for (int level = 1; level < highest; level++) {
        size_t which = 0;
        while (level >= thresholds.at(which)) {
            which++;
        }
        const upgrade_class& chosen = classes.at(which);
        out.push_back({level, step_price(price, chosen), chosen.item_index, chosen.amount, level >= plain});
    }
    return out;
}
