#include "route_chances.h"

#include <algorithm>
#include <format>
#include <functional>
#include <iterator>
#include <ranges>
#include <stdexcept>
#include <utility>

namespace {
    constexpr int long_run = 2000; // choices, an even number, where it began makes no difference then
}

void game::route_chances::begin() {
    walks++;
    open.reset();
}

void game::route_chances::end() {
    if (open) {
        branch& last = nodes.at(open->from).at(open->number);
        if (open->areas.size() > last.last.size()) {
            last.last = std::move(open->areas);
        }
        open.reset();
    }
}

void game::route_chances::take(const node& at, const std::vector<int>& cases, const std::size_t number) {
    if (open) {
        std::optional<outcome>& end = nodes.at(open->from).at(open->number).end;
        outcome now{std::move(open->areas), at};
        if (end && *end != now) {
            throw std::runtime_error(std::format("Branch {} of the choice at {:#x} in room {} leads to different ways", open->number, open->from.place, open->from.area));
        }
        end = std::move(now);
    }
    else if (!start) {
        start = at;
    }
    std::vector<branch>& branches = nodes[at];
    if (branches.empty()) {
        std::ranges::transform(cases, std::back_inserter(branches), [](const int of_branch) { return branch{.cases = of_branch}; });
    }
    branches.at(number).taken++;
    open = {at, number};
}

void game::route_chances::choose(const way_choice& choice) {
    choices += walks == 1 ? 1 : 0;
    if (choice.draws.empty()) {
        take({choice.area, choice.command}, {cases_of_draw}, 0);
    }
    for (const way_draw& draw : choice.draws) {
        take({choice.area, draw.place}, draw.cases, draw.taken);
    }
}

void game::route_chances::come_into(const int area) {
    if (open) {
        open->areas.push_back(area);
    }
    else if (walks == 1) {
        first_areas.push_back(area);
    }
}

bool game::route_chances::decides(const std::uint32_t place) const {
    return std::ranges::contains(nodes | std::views::keys, place, &node::place);
}

std::size_t game::route_chances::rarest(const int area, const std::uint32_t place, const std::vector<int>& cases) const {
    const auto known = nodes.find({area, place});
    std::size_t out = 0;
    int least = -1;
    for (std::size_t number = 0; number < cases.size(); number++) {
        const int taken = known != nodes.end() ? known->second.at(number).taken : 0;
        if (cases[number] > 0 && (least < 0 || taken < least)) {
            least = taken;
            out = number;
        }
    }
    return out;
}

template <class F>
void game::route_chances::follow(const int steps, const F& tell) const {
    if (!start) {
        return;
    }
    std::map<node, double> now{{*start, 1.0}};
    for (int step = 0; step < steps && !now.empty(); step++) {
        std::map<node, double> after;
        while (!now.empty()) {
            std::map<node, double> inner; // draws in a branch belong to the same choice
            for (const auto& [at, chance] : now) {
                const std::vector<branch>& branches = nodes.at(at);
                const int cases = std::ranges::fold_left(branches | std::views::filter(&branch::is_known) | std::views::transform(&branch::cases), 0, std::plus());
                for (const branch& one : branches) {
                    if (one.cases == 0) {
                        continue;
                    }
                    if (!one.is_known()) {
                        tell(at, nullptr, 0.0);
                        continue;
                    }
                    const double share = chance * one.cases / cases;
                    tell(at, one.end ? &one.end->areas : &one.last, share);
                    if (one.end) {
                        (one.end->areas.empty() ? inner : after)[one.end->next] += share;
                    }
                }
            }
            now = std::move(inner);
        }
        now = std::move(after);
    }
}

bool game::route_chances::misses_some() const {
    bool out = false;
    follow(choices, [&out](const node&, const std::vector<int>* const areas, double) { out = out || areas == nullptr; });
    return out;
}

std::vector<game::route_way> game::route_chances::get_ways() const {
    std::map<std::pair<int, int>, double> times;
    std::map<int, double> left;
    const auto go = [&](const int from, const std::vector<int>& areas, const double chance) {
        int here = from;
        for (const int area : areas) {
            times[{here, area}] += chance;
            left[here] += chance;
            here = area;
        }
    };
    follow(long_run, [&](const node& at, const std::vector<int>* const areas, const double chance) {
        if (areas != nullptr) {
            go(at.area, *areas, chance);
        }
    });
    // no draw tells how likely its first path is
    const std::map<int, double> decided = left;
    for (std::size_t at = 1; at < first_areas.size(); at++) {
        if (!decided.contains(first_areas[at - 1])) {
            go(first_areas[at - 1], {first_areas[at]}, 1);
        }
    }
    std::vector<route_way> out;
    for (const auto& [way, count] : times) {
        out.push_back({way.first, way.second, count / left.at(way.first)});
    }
    std::ranges::stable_sort(out, std::ranges::greater(), &route_way::chance);
    return out;
}
