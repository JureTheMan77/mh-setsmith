//
// Two chains that keep a gauge level: one that spends it and one that fills it.
//

#ifndef MHFU_APP_GAUGE_MIX_H
#define MHFU_APP_GAUGE_MIX_H

#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include "move_edge.h"

namespace user_data {
    class gauge_mix {
    private:
        //// these fields cannot be changed
        std::vector<std::size_t> spending;
        std::optional<std::vector<std::size_t>> filling;
        double price;
        ////

    public:
        gauge_mix(std::vector<std::size_t> spending, std::optional<std::vector<std::size_t>> filling, const double price)
            : spending(std::move(spending)), filling(std::move(filling)), price(price) {
        }

        // the places of its steps
        [[nodiscard]] const std::vector<std::size_t>& get_spending() const {
            return spending;
        }

        // nothing when the first one takes nothing from the gauge
        [[nodiscard]] const std::optional<std::vector<std::size_t>>& get_filling() const {
            return filling;
        }

        // the damage a unit of the gauge is worth
        [[nodiscard]] double get_price() const {
            return price;
        }
    };

    // The most damage in a time without the gauge running out. Nothing when no chain comes back to its start, or none fills the gauge.
    [[nodiscard]] std::optional<gauge_mix> best_mix(const std::vector<move_edge>& steps, double frames_of_wear = 0);
} // user_data

#endif //MHFU_APP_GAUGE_MIX_H
