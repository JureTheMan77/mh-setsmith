#include "route_chain.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <numeric>
#include <optional>
#include <ranges>
#include <set>
#include <tuple>
#include <utility>

namespace {
    constexpr double exact = 1e9; // chances that differ less are the same
    constexpr std::size_t most_seen = 2000; // far more than any monster of the game needs
    constexpr int long_run = 200000; // steps
    constexpr double settled = 1e-15;

    // the chance of every stop it may be in, all of them in the same area
    using guess = std::map<std::size_t, double>;

    std::int64_t rounded(const double chance) {
        return std::llround(chance * exact);
    }

    std::vector<game::route_turn> turns_of(const guess& to, const std::function<int(std::size_t)>& area) {
        std::vector<game::route_turn> out;
        std::ranges::transform(to, std::back_inserter(out), [](const auto& one) { return game::route_turn{one.first, one.second}; });
        std::ranges::stable_sort(out, {}, [&](const game::route_turn& turn) { return std::tuple(-rounded(turn.chance), area(turn.to)); });
        return out;
    }

    // the stops it may come to from the first one, the nearest first
    std::vector<std::size_t> order_of(const game::route_chain& chain) {
        std::vector<std::size_t> out;
        if (!chain.empty()) {
            out.push_back(0);
        }
        for (std::size_t at = 0; at < out.size(); at++) {
            for (const game::route_turn& turn : chain.at(out[at]).turns) {
                if (!std::ranges::contains(out, turn.to)) {
                    out.push_back(turn.to);
                }
            }
        }
        return out;
    }

    // only these stops, in this order
    game::route_chain part_of(const game::route_chain& chain, const std::vector<std::size_t>& stops) {
        game::route_chain out;
        for (const std::size_t stop : stops) {
            game::route_stop one{.area = chain.at(stop).area};
            for (const game::route_turn& turn : chain.at(stop).turns) {
                if (const auto to = std::ranges::find(stops, turn.to); to != stops.end()) {
                    one.turns.push_back({static_cast<std::size_t>(to - stops.begin()), turn.chance});
                }
            }
            out.push_back(std::move(one));
        }
        return out;
    }

    // stops in the same area with the same ways out become one
    game::route_chain merged(const game::route_chain& chain) {
        std::vector<std::size_t> group(chain.size(), 0);
        std::size_t groups = 0;
        for (bool parted = true; parted;) {
            std::map<std::pair<int, std::map<std::size_t, std::int64_t>>, std::size_t> known;
            std::vector<std::size_t> now;
            for (const game::route_stop& stop : chain) {
                guess to;
                for (const game::route_turn& turn : stop.turns) {
                    to[group[turn.to]] += turn.chance;
                }
                std::map<std::size_t, std::int64_t> seen;
                for (const auto& [one, chance] : to) {
                    seen.emplace(one, rounded(chance));
                }
                now.push_back(known.try_emplace({stop.area, std::move(seen)}, known.size()).first->second);
            }
            parted = known.size() > groups;
            groups = known.size();
            group = std::move(now);
        }
        game::route_chain out(groups, game::route_stop{.area = 0});
        for (std::size_t at = 0; at < chain.size(); at++) {
            out.at(group[at]).area = chain[at].area;
        }
        for (std::size_t at = 0; at < chain.size(); at++) {
            guess to;
            for (const game::route_turn& turn : chain[at].turns) {
                to[group[turn.to]] += turn.chance;
            }
            out.at(group[at]).turns = turns_of(to, [&out](const std::size_t stop) { return out.at(stop).area; });
        }
        // the first stop is in the first group
        return part_of(out, order_of(out));
    }

    // Every stop is what the areas so far tell about where it is. Nothing when that never comes to an end.
    std::optional<game::route_chain> as_seen(const game::route_chain& chain) {
        std::map<std::map<std::size_t, std::int64_t>, std::size_t> known;
        std::vector<guess> guesses;
        const auto number_of = [&](guess one) {
            std::map<std::size_t, std::int64_t> sign;
            for (const auto& [stop, chance] : one) {
                sign.emplace(stop, rounded(chance));
            }
            const auto [found, added] = known.try_emplace(std::move(sign), guesses.size());
            if (added) {
                guesses.push_back(std::move(one));
            }
            return found->second;
        };
        game::route_chain out;
        if (!chain.empty()) {
            number_of({{0, 1.0}});
        }
        for (std::size_t at = 0; at < guesses.size(); at++) {
            if (at == most_seen) {
                return std::nullopt;
            }
            std::map<int, guess> next;
            double all = 0;
            for (const auto& [stop, chance] : guess(guesses[at])) {
                for (const game::route_turn& turn : chain.at(stop).turns) {
                    next[chain.at(turn.to).area][turn.to] += chance * turn.chance;
                    all += chance * turn.chance;
                }
            }
            guess to;
            for (auto& [area, stops] : next) {
                const double sum = std::ranges::fold_left(stops | std::views::values, 0.0, std::plus());
                std::ranges::for_each(stops | std::views::values, [sum](double& chance) { chance /= sum; });
                to[number_of(std::move(stops))] += sum / all;
            }
            out.push_back({.area = chain.at(guesses[at].begin()->first).area, .turns = turns_of(to, [&](const std::size_t stop) { return chain.at(guesses.at(stop).begin()->first).area; })});
        }
        return out;
    }

    // where it may come from every stop
    std::vector<std::set<std::size_t>> reached(const game::route_chain& chain) {
        std::vector<std::set<std::size_t>> out;
        for (std::size_t from = 0; from < chain.size(); from++) {
            std::set<std::size_t> seen;
            std::vector<std::size_t> open{from};
            while (!open.empty()) {
                const std::size_t at = open.back();
                open.pop_back();
                for (const game::route_turn& turn : chain.at(at).turns) {
                    if (seen.insert(turn.to).second) {
                        open.push_back(turn.to);
                    }
                }
            }
            out.push_back(std::move(seen));
        }
        return out;
    }
}

game::route_chain game::shortest_chain(const route_chain& whole) {
    const route_chain short_one = merged(whole);
    const std::optional<route_chain> seen = as_seen(short_one);
    return seen ? merged(*seen) : short_one;
}

bool game::has_end(const route_chain& chain) {
    return chain.empty() || std::ranges::any_of(chain, [](const route_stop& stop) { return stop.turns.empty(); });
}

game::route_chain game::lasting_chain(const route_chain& whole) {
    if (has_end(whole)) {
        return whole;
    }
    const std::vector<std::set<std::size_t>> reach = reached(whole);
    std::set<std::size_t> kept;
    std::set<int> areas;
    for (std::size_t at = 0; at < whole.size(); at++) {
        if (std::ranges::all_of(reach[at], [&](const std::size_t other) { return reach[other].contains(at); })) {
            kept.insert(at);
            areas.insert(whole[at].area);
        }
    }
    if (std::ranges::any_of(kept, [&](const std::size_t stop) { return reach[*kept.begin()] != reach[stop]; })) {
        return whole;
    }
    for (std::size_t at = 0; at < whole.size(); at++) {
        if (!areas.contains(whole[at].area)) {
            kept.insert(at);
            kept.insert(reach[at].begin(), reach[at].end());
        }
    }
    std::vector<std::size_t> stops = order_of(whole);
    std::erase_if(stops, [&kept](const std::size_t stop) { return !kept.contains(stop); });
    return part_of(whole, stops);
}

game::route_chain game::chain_of(const std::vector<int>& areas, const bool returns) {
    route_chain out;
    for (std::size_t at = 0; at < areas.size(); at++) {
        out.push_back({.area = areas[at]});
        if (at + 1 < areas.size()) {
            out.back().turns.push_back({at + 1, 1});
        }
        else if (returns) {
            out.back().turns.push_back({0, 1});
        }
    }
    return out;
}

std::vector<game::route_way> game::ways_of(const route_chain& chain) {
    // It waits every second time, so that the chances settle in a round too.
    std::vector<double> now(chain.size(), 0);
    std::vector<double> visits(chain.size(), 0);
    if (!chain.empty()) {
        now.front() = 1;
    }
    for (int step = 0; step < long_run; step++) {
        std::vector<double> next(chain.size(), 0);
        for (std::size_t at = 0; at < chain.size(); at++) {
            visits[at] += now[at];
            next[at] += chain[at].turns.empty() ? now[at] : now[at] / 2;
            for (const route_turn& turn : chain[at].turns) {
                next[turn.to] += now[at] * turn.chance / 2;
            }
        }
        const double change = std::inner_product(now.begin(), now.end(), next.begin(), 0.0, std::plus(), [](const double one, const double other) { return std::abs(one - other); });
        now = std::move(next);
        if (change < settled) {
            break;
        }
    }
    // the first steps count only for an area that it leaves for good
    const std::vector<std::set<std::size_t>> reach = reached(chain);
    const auto lasts = [&](const std::size_t at) { return !reach[at].empty() && std::ranges::all_of(reach[at], [&](const std::size_t other) { return reach[other].contains(at); }); };
    std::set<int> lasting;
    for (std::size_t at = 0; at < chain.size(); at++) {
        if (lasts(at)) {
            lasting.insert(chain[at].area);
        }
    }
    std::map<std::pair<int, int>, double> times;
    std::map<int, double> left;
    for (std::size_t at = 0; at < chain.size(); at++) {
        const double weight = lasts(at) ? now[at] : lasting.contains(chain[at].area) ? 0 : visits[at];
        for (const route_turn& turn : chain[at].turns) {
            if (weight > 0) {
                times[{chain[at].area, chain[turn.to].area}] += weight * turn.chance;
                left[chain[at].area] += weight * turn.chance;
            }
        }
    }
    std::vector<route_way> out;
    for (const auto& [way, count] : times) {
        out.push_back({way.first, way.second, count / left.at(way.first)});
    }
    std::ranges::stable_sort(out, {}, [](const route_way& way) { return -rounded(way.chance); });
    return out;
}
