#include "route_chances.h"

#include <algorithm>
#include <format>
#include <functional>
#include <iterator>
#include <ranges>
#include <stdexcept>
#include <utility>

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

bool game::route_chances::is_open() const {
    return open && !nodes.at(open->from).at(open->number).end;
}

void game::route_chances::branch_out(const node& at, const double chance, const std::function<void(const branch&, double)>& tell) const {
    const std::vector<branch>& branches = nodes.at(at);
    const int cases = std::ranges::fold_left(branches | std::views::filter(&branch::is_known) | std::views::transform(&branch::cases), 0, std::plus());
    for (const branch& one : branches) {
        if (one.cases == 0 || !one.is_known()) {
            continue;
        }
        const double share = chance * one.cases / cases;
        // draws in a branch belong to the same choice
        if (one.end && one.end->areas.empty()) {
            branch_out(one.end->next, share, tell);
        }
        else {
            tell(one, share);
        }
    }
}

game::route_chain game::route_chances::get_chain() const {
    route_chain out;
    // one stop after the other, the first of them with this chance
    const auto go = [&out](std::size_t from, double chance, const std::vector<int>& areas, const std::size_t count) {
        for (const int area : areas | std::views::take(count)) {
            out.at(from).turns.push_back({out.size(), std::exchange(chance, 1.0)});
            from = out.size();
            out.push_back({.area = area});
        }
        return std::pair(from, chance);
    };
    if (first_areas.empty()) {
        return out;
    }
    out.push_back({.area = first_areas.front()});
    const std::size_t begins = go(0, 1, first_areas | std::views::drop(1) | std::ranges::to<std::vector>(), first_areas.size()).first;
    if (!start) {
        return shortest_chain(out);
    }
    std::map<node, std::size_t> known{{*start, begins}};
    std::vector<node> open_nodes{*start};
    for (std::size_t number = 0; number < open_nodes.size(); number++) {
        const node at = open_nodes[number];
        branch_out(at, 1, [&](const branch& one, const double chance) {
            const std::vector<int>& areas = one.end ? one.end->areas : one.last;
            const auto [from, left] = go(known.at(at), chance, areas, one.end ? areas.size() - 1 : areas.size());
            if (one.end) {
                const auto [found, added] = known.try_emplace(one.end->next, out.size());
                if (added) {
                    out.push_back({.area = areas.back()});
                    open_nodes.push_back(one.end->next);
                }
                out.at(from).turns.push_back({found->second, left});
            }
        });
    }
    return shortest_chain(out);
}
