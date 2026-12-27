#include "best_cycle.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numeric>

namespace user_data {
    namespace {
        constexpr double noise = 1e-12; // of the largest sum
        constexpr std::size_t nothing = static_cast<std::size_t>(-1);

        // the step taken into every place, a circle among them does more than the rate it was looked for with
        using ways = std::vector<std::size_t>;

        std::optional<std::vector<std::size_t>> circle_in(const ways& into, const std::vector<move_edge>& steps) {
            constexpr std::size_t unseen = nothing;
            std::vector<std::size_t> seen_from(into.size(), unseen);
            for (std::size_t start = 0; start < into.size(); start++) {
                std::size_t place = start;
                while (into.at(place) != nothing && seen_from.at(place) == unseen) {
                    seen_from.at(place) = start;
                    place = steps.at(into.at(place)).get_from();
                }
                if (into.at(place) == nothing || seen_from.at(place) != start) {
                    continue;
                }
                std::vector<std::size_t> out;
                const std::size_t first = place;
                do {
                    out.push_back(into.at(place));
                    place = steps.at(into.at(place)).get_from();
                } while (place != first);
                std::ranges::reverse(out);
                return out;
            }
            return std::nullopt;
        }
    }

    // The rate goes up from circle to circle: one that does more than the rate has a sum above 0 when every step pays the
    // rate for its time, and looking for the longest way (Bellman-Ford) then runs into it. No such circle, no better chain.
    std::optional<std::vector<std::size_t>> best_cycle(const std::vector<move_edge>& steps, const double frames_of_wear, const double damage_of_gauge) {
        std::size_t places = 0;
        std::vector<double> damage;
        std::vector<double> frames;
        for (const move_edge& step : steps) {
            places = std::max({places, step.get_from() + 1, step.get_to() + 1});
            damage.push_back(step.get_damage().get_total() + step.get_gauge() * damage_of_gauge);
            frames.push_back(step.get_frames() + step.get_wear() * frames_of_wear);
        }
        const auto sum_of = [](const std::vector<std::size_t>& circle, const std::vector<double>& what) {
            return std::transform_reduce(circle.begin(), circle.end(), 0.0, std::plus{}, [&](const std::size_t step) { return what.at(step); });
        };

        std::optional<std::vector<std::size_t>> best;
        // below every circle, so the first one counts even when it only takes from the gauge
        double rate = -1;
        for (std::size_t index = 0; index < steps.size(); index++) {
            rate = std::min(rate, damage.at(index) < 0 ? damage.at(index) / std::max(frames.at(index), 0.5) - 1 : rate);
        }
        double largest = 1;
        for (std::size_t index = 0; index < steps.size(); index++) {
            largest = std::max(largest, std::abs(damage.at(index)) + frames.at(index));
        }
        const double least = std::max(1e-9, noise * largest * static_cast<double>(places));
        std::vector<double> longest(places, 0);
        ways into(places, nothing);
        bool longer = true;
        while (longer) {
            longer = false;
            for (std::size_t index = 0; index < steps.size(); index++) {
                const double now = longest.at(steps.at(index).get_from()) + damage.at(index) - rate * frames.at(index);
                if (now > longest.at(steps.at(index).get_to()) + least) {
                    longest.at(steps.at(index).get_to()) = now;
                    into.at(steps.at(index).get_to()) = index;
                    longer = true;
                }
            }
            if (const std::optional<std::vector<std::size_t>> circle = circle_in(into, steps)) {
                const double time = sum_of(*circle, frames);
                if (const double found = time > 0 ? sum_of(*circle, damage) / time : rate; found > rate) {
                    rate = found;
                    best = circle;
                }
                else {
                    return best; // no better than by the rounding
                }
                std::ranges::fill(longest, 0);
                std::ranges::fill(into, nothing);
            }
        }
        return best;
    }
} // user_data
