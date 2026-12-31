#include "route_summary.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <ranges>
#include <utility>

namespace {
    // where it came from and where it is, which decides where it goes next
    using step = std::pair<int, int>;

    // the most frequent next area, the lower one of two
    int usual_next(const std::map<int, int>& counts) {
        return std::ranges::max_element(counts, {}, &std::pair<const int, int>::second)->first;
    }

    void find_round(const std::vector<game::area_visit>& walk, game::creature_route& out) {
        std::map<step, std::map<int, int>> next;
        std::map<step, int> seen;
        for (std::size_t at = 1; at < walk.size(); at++) {
            const step now = {walk[at - 1].area, walk[at].area};
            seen[now]++;
            if (at + 1 < walk.size()) {
                next[now][walk[at + 1].area]++;
            }
        }
        // what comes after the end of the walk is not known, so nothing leads to steps that are only there
        for (std::size_t at = walk.size(); at-- > 2; ) {
            if (const auto after = next.find({walk[at - 1].area, walk[at].area}); after != next.end() && !after->second.empty()) {
                break;
            }
            next[{walk[at - 2].area, walk[at - 1].area}].erase(walk[at].area);
        }
        const auto often = std::ranges::max_element(seen, {}, &std::pair<const step, int>::second);
        if (often == seen.end() || often->second == 1) {
            out.round = walk | std::views::transform(&game::area_visit::area) | std::ranges::to<std::vector>();
            return;
        }
        std::vector<step> way;
        step now = often->first;
        while (!std::ranges::contains(way, now)) {
            way.push_back(now);
            const auto after = next.find(now);
            if (after == next.end() || after->second.empty()) {
                break;
            }
            now = {now.second, usual_next(after->second)};
        }
        const auto first = std::ranges::find(way, now);
        out.returns = true;
        out.round = std::ranges::subrange(first, way.end()) | std::views::transform(&step::second) | std::ranges::to<std::vector>();
        // it begins where the monster got into it
        for (const game::area_visit& one : walk) {
            if (const auto start = std::ranges::find(out.round, one.area); start != out.round.end()) {
                std::ranges::rotate(out.round, start);
                break;
            }
        }
    }
}

game::creature_route game::summary_of(const std::vector<area_visit>& walk) {
    creature_route out;
    find_round(walk, out);
    struct stay {
        int frames = 0;
        double x = 0;
        double z = 0;
    };
    std::map<int, stay> stays;
    std::map<step, int> ways;
    for (std::size_t at = 0; at < walk.size(); at++) {
        stay& here = stays[walk[at].area];
        here.frames += walk[at].frames;
        here.x += walk[at].frames * walk[at].x;
        here.z += walk[at].frames * walk[at].z;
        if (at > 0) {
            ways[{walk[at - 1].area, walk[at].area}]++;
        }
    }
    const int all = std::ranges::fold_left(stays | std::views::values | std::views::transform(&stay::frames), 0, std::plus());
    for (const auto& [area, here] : stays) {
        out.areas.push_back({.area = area, .share = static_cast<double>(here.frames) / all, .x = here.x / here.frames, .z = here.z / here.frames});
    }
    for (const auto& [way, count] : ways) {
        out.ways.push_back({way.first, way.second, count});
    }
    std::ranges::stable_sort(out.areas, std::ranges::greater{}, &route_area::share);
    std::ranges::stable_sort(out.ways, std::ranges::greater{}, &route_way::times);
    return out;
}
