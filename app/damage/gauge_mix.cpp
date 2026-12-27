#include "gauge_mix.h"

#include <cmath>

#include "best_cycle.h"

namespace user_data {
    namespace {
        constexpr double level = 1e-9; // of the gauge in a frame, only the rounding
        constexpr double above_everything = 1e4; // damage for a unit of the gauge, so that only the gauge counts

        struct sums {
            double damage = 0;
            double gauge = 0;
        };

        // in a frame
        sums rates_of(const std::vector<std::size_t>& circle, const std::vector<move_edge>& steps, const double frames_of_wear) {
            sums out;
            double frames = 0;
            for (const std::size_t place : circle) {
                const move_edge& step = steps.at(place);
                out.damage += step.get_damage().get_total();
                out.gauge += step.get_gauge();
                frames += step.get_frames() + step.get_wear() * frames_of_wear;
            }
            return {out.damage / frames, out.gauge / frames};
        }
    }

    // The gauge gets the price at which spending and filling are worth the same. A chain worth more at that price takes the place
    // of the one on its side of the gauge, without such a chain the two are the best there are.
    std::optional<gauge_mix> best_mix(const std::vector<move_edge>& steps, const double frames_of_wear) {
        std::optional<std::vector<std::size_t>> spending = best_cycle(steps, frames_of_wear);
        if (!spending) {
            return std::nullopt;
        }
        sums spent = rates_of(*spending, steps, frames_of_wear);
        if (spent.gauge > -level) {
            return gauge_mix(std::move(*spending), std::nullopt, 0);
        }
        std::optional<std::vector<std::size_t>> filling = best_cycle(steps, frames_of_wear, above_everything);
        sums filled = rates_of(*filling, steps, frames_of_wear);
        if (filled.gauge < level) {
            return std::nullopt;
        }
        while (true) {
            const double price = (spent.damage - filled.damage) / (filled.gauge - spent.gauge);
            std::optional<std::vector<std::size_t>> found = best_cycle(steps, frames_of_wear, price);
            const sums other = rates_of(*found, steps, frames_of_wear);
            if (other.damage + price * other.gauge <= spent.damage + price * spent.gauge + 1e-6) {
                return gauge_mix(std::move(*spending), std::move(filling), price);
            }
            if (std::abs(other.gauge) < level) {
                // the most at this price and nothing to pay for
                return gauge_mix(std::move(*found), std::nullopt, price);
            }
            if (other.gauge < 0) {
                spending = std::move(found);
                spent = other;
            }
            else {
                filling = std::move(found);
                filled = other;
            }
        }
    }
} // user_data
