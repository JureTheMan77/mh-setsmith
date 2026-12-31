#include "farm_reader.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>

#include "weighted_list.h"

namespace {
    // 0x09C246A0 takes the last list whose goal is reached
    constexpr std::array<std::uint32_t, 6> mine_lists = {0x09CCB750, 0x09CCB7C8, 0x09CCB860, 0x09CCB900, 0x09CCB9C0, 0x09CCBA90};
    // by spot: the percent of the three weights of an item
    constexpr std::uint32_t mine_spots = 0x09CCE158;
    constexpr std::uint32_t spot_count = 7;
    constexpr std::uint32_t spot_length = 3;

    // 0x09C24B40, 0x09A8E6F0 takes the list
    constexpr std::array<std::uint32_t, 5> bug_lists = {0x09CCBB68, 0x09CCBC40, 0x09CCBD70, 0x09CCBED8, 0x09CCC068};

    constexpr std::uint32_t net_list = 0x09CCC220;
    constexpr std::uint32_t field_list = 0x09CCC270;
    constexpr std::uint32_t red_list = 0x09CCC2C8;
    constexpr std::uint32_t green_list = 0x09CCC300;
    constexpr std::uint32_t yellow_list = 0x09CCC338;

    // 0x09C255D8: the first thing is always the piece, the others are so in 60 of 100 cases
    constexpr int dark_piece = 0x306;
    constexpr int dark_stone = 0x307;
    constexpr double further_piece = 60;
    constexpr int cave_goal = 0x10; // the chief opens it with his gift for this one

    // both goals of a list are the same step, one of the guild and one of the village
    game::unlock either(const game::unlock& one, const game::unlock& other) {
        game::unlock out{true, one.quests};
        out.quests.insert(out.quests.end(), other.quests.begin(), other.quests.end());
        return out;
    }

    // the first list is there from the start, the bugs end a list before the mine does
    std::vector<game::unlock> level_unlocks(const game::progress_reader& progress) {
        return {{}, either(progress.after_goal(0x14), progress.after_goal(0x24)), either(progress.after_goal(0x67), progress.after_goal(0x26)), progress.after_goal(0x78), progress.after_goal(0x7A), progress.after_goal(0x7E)};
    }

    void add_mine(const game::loaded_module& sub, const std::vector<game::unlock>& after, const int item_count, std::vector<game::farm_item>& out) {
        for (std::size_t level = 0; level < mine_lists.size(); level++) {
            for (const game::weighted_item& one : game::read_weighted(sub, mine_lists[level], {.amount = 2, .weights = {3, 4, 5}, .length = 6}, item_count)) {
                std::vector<double> chances;
                for (std::uint32_t spot = 0; spot < spot_count; spot++) {
                    double chance = 0;
                    int percent = 0;
                    for (std::uint32_t way = 0; way < spot_length; way++) {
                        const int part = sub.u8(mine_spots + spot_length * spot + way);
                        percent += part;
                        chance += part * one.weights[way] / 100.0;
                    }
                    game::check_sum(percent, 100, std::format("The ways of the spot {} in the mine", spot));
                    chances.push_back(chance);
                }
                const auto [least, most] = std::ranges::minmax(chances);
                out.push_back({game::farm_place::mine, static_cast<int>(level), after.at(level), one.item_index, one.amount, least, most});
            }
        }
    }

    void add_bugs(const game::loaded_module& sub, const std::vector<game::unlock>& after, const int item_count, std::vector<game::farm_item>& out) {
        for (std::size_t level = 0; level < bug_lists.size(); level++) {
            for (const game::weighted_item& one : game::read_weighted(sub, bug_lists[level], {.amount = 2, .weights = {3, 4, 5, 6, 7, 8}, .length = 10}, item_count)) {
                const auto [least, most] = std::ranges::minmax(one.weights);
                out.push_back({game::farm_place::bugs, static_cast<int>(level), after.at(level), one.item_index, one.amount, static_cast<double>(least), static_cast<double>(most)});
            }
        }
    }

    void add_one_list(const game::loaded_module& sub, const game::farm_place place, const std::uint32_t list, const int item_count, std::vector<game::farm_item>& out) {
        for (const game::weighted_item& one : game::read_weighted(sub, list, {.amount = 3, .weights = {2}, .length = 4}, item_count)) {
            const double chance = one.weights.front();
            out.push_back({place, 0, {}, one.item_index, one.amount, chance, chance});
        }
    }
}

std::vector<game::farm_item> game::read_farm(const loaded_module& sub, const progress_reader& progress, const int item_count) {
    const std::vector<unlock> after = level_unlocks(progress);
    std::vector<farm_item> out;
    add_mine(sub, after, item_count, out);
    add_bugs(sub, after, item_count, out);
    add_one_list(sub, farm_place::net, net_list, item_count, out);
    add_one_list(sub, farm_place::field, field_list, item_count, out);
    add_one_list(sub, farm_place::field_red, red_list, item_count, out);
    add_one_list(sub, farm_place::field_green, green_list, item_count, out);
    add_one_list(sub, farm_place::field_yellow, yellow_list, item_count, out);
    out.push_back({farm_place::cave, 0, progress.after_goal(cave_goal), dark_piece, 1, further_piece, 100});
    out.push_back({farm_place::cave, 0, progress.after_goal(cave_goal), dark_stone, 1, 0, 100 - further_piece});
    return out;
}
