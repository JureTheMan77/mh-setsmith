#include "trenya_reader.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <map>
#include <string>
#include <utility>

#include "weighted_list.h"

namespace {
    constexpr std::uint32_t costs = 0x09AFFA78;
    constexpr std::uint32_t cost_count = 5;

    // How it goes is drawn when he leaves, 0x09A8FCE0: weights of 16. 0x09C25C08 draws the rest.
    constexpr std::uint32_t luck_weights = 0x09AFFA88;
    constexpr std::uint32_t luck_count = 6;
    constexpr int luck_sum = 16;

    // by luck: the percent for a level lower, the same, one and two higher
    constexpr std::uint32_t moves = 0x09CCE198;
    constexpr std::uint32_t move_steps = 0x09CCE1B0;
    constexpr std::uint32_t move_count = 4;
    constexpr std::uint32_t first_levels = 0x09CCE1B8; // by cost
    constexpr int level_count = 20;

    // seven times he finds something or not, of 32, one row for the first three kinds of luck and one for the others
    constexpr std::uint32_t finds = 0x09CCE1C0;
    constexpr std::uint32_t find_count = 7;
    constexpr double find_sum = 32;

    constexpr std::uint32_t lists = 0x09CCDF08;

    int s8(const game::loaded_module& module, const std::uint32_t address) {
        return static_cast<std::int8_t>(module.u8(address));
    }

    double things_brought(const game::loaded_module& sub, const std::uint32_t luck) {
        double out = 0;
        for (std::uint32_t find = 0; find < find_count; find++) {
            out += sub.u8(finds + (luck < 3 ? 0 : find_count) + find) / find_sum;
        }
        return out;
    }

    // how much of what he brings comes from a level
    std::map<int, double> level_shares(const game::loaded_module& lobby, const game::loaded_module& sub, const std::uint32_t cost) {
        std::map<int, double> out;
        double all = 0;
        int weights = 0;
        for (std::uint32_t luck = 0; luck < luck_count; luck++) {
            const int weight = lobby.u8(luck_weights + luck);
            weights += weight;
            const double things = weight * things_brought(sub, luck);
            all += things;
            int percent = 0;
            for (std::uint32_t move = 0; move < move_count; move++) {
                const int part = sub.u8(moves + move_count * luck + move);
                percent += part;
                if (part > 0) {
                    out[std::clamp(sub.u8(first_levels + cost) + s8(sub, move_steps + move), 0, level_count - 1)] += things * part / 100;
                }
            }
            game::check_sum(percent, 100, std::format("The levels of Trenya with luck {}", luck));
        }
        game::check_sum(weights, luck_sum, "The luck of Trenya");
        for (auto& [level, share] : out) {
            share /= all;
        }
        return out;
    }
}

std::vector<game::trenya_item> game::read_trenya(const loaded_module& lobby, const loaded_module& sub, const int item_count) {
    std::vector<trenya_item> out;
    for (int place = 0; place < trenya_places; place++) {
        for (std::uint32_t cost = 0; cost < cost_count; cost++) {
            std::map<std::pair<int, int>, double> chances;
            for (const auto& [level, share] : level_shares(lobby, sub, cost)) {
                const std::uint32_t list = sub.u32(lists + 4 * static_cast<std::uint32_t>(place * level_count + level));
                for (const weighted_item& one : read_weighted(sub, list, {.amount = 2, .weights = {3}, .length = 4}, item_count)) {
                    chances[{one.item_index, one.amount}] += share * one.weights.front();
                }
            }
            for (const auto& [what, chance] : chances) {
                out.push_back({place, lobby.u16(costs + 2 * cost), what.first, what.second, chance});
            }
        }
    }
    return out;
}
