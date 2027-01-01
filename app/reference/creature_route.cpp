#include "creature_route.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace {
    constexpr double near_enough = 1e-6;

    // whether the two chains lead through the same areas when one begins at this stop of the other
    bool goes_along(const std::vector<user_data::route_stop>& one, const std::vector<user_data::route_stop>& other, const std::size_t begins) {
        std::vector<std::optional<std::size_t>> partner(one.size());
        partner.at(0) = begins;
        std::vector<std::size_t> open{0};
        while (!open.empty()) {
            const user_data::route_stop& here = one.at(open.back());
            const user_data::route_stop& there = other.at(*partner.at(open.back()));
            open.pop_back();
            if (here.get_area() != there.get_area() || here.get_turns().size() != there.get_turns().size()) {
                return false;
            }
            for (const user_data::route_turn& turn : here.get_turns()) {
                const auto same = std::ranges::find_if(there.get_turns(), [&](const user_data::route_turn& its) { return other.at(its.get_to()).get_area() == one.at(turn.get_to()).get_area() && std::abs(its.get_chance() - turn.get_chance()) < near_enough; });
                if (same == there.get_turns().end()) {
                    return false;
                }
                std::optional<std::size_t>& known = partner.at(turn.get_to());
                if (!known) {
                    known = same->get_to();
                    open.push_back(turn.get_to());
                }
                else if (*known != same->get_to()) {
                    return false;
                }
            }
        }
        return true;
    }
}

bool user_data::creature_route::looks_like(const creature_route& other) const {
    if (chain.size() != other.chain.size() || nest.transform(&route_nest::get_area) != other.nest.transform(&route_nest::get_area)) {
        return false;
    }
    for (std::size_t begins = 0; begins < chain.size(); begins++) {
        if (goes_along(chain, other.chain, begins)) {
            return true;
        }
    }
    return chain.empty();
}
