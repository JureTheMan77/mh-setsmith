#include "gift_reader.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <stdexcept>

namespace {
    constexpr std::uint32_t give_function = 0x09A9A840; // (villager, item, amount)

    using enum game::villager;
    using enum game::deed;

    enum class need { goal, stage, either, both, guild, guild_g };

    // The call that gives it, in 0x09A90F90 and one in 0x09A8FE78, and what the villagers ask for before it. They are asked for in the functions
    // from 0x09A93520 on. The numbers are goals but for stage.
    struct source {
        std::uint32_t call;
        game::villager giver;
        need what;
        int first = 0;
        int second = 0;
    };

    constexpr source sources[] = {
        // the village chief
        {0x09A911E4, chief, need::goal, 0x0C}, {0x09A91234, chief, need::goal, 0x0E}, {0x09A91284, chief, need::goal, 0x10}, {0x09A912D4, chief, need::goal, 0x12}, {0x09A91324, chief, need::both, 0x12, 0x14}, {0x09A91374, chief, need::goal, 0x16},
        // spheres and jewels
        {0x09A91784, artisan, need::stage, 2}, {0x09A917BC, artisan, need::stage, 3}, {0x09A917F4, artisan, need::stage, 4}, {0x09A9182C, artisan, need::stage, 5}, {0x09A91864, artisan, need::stage, 6}, {0x09A9189C, artisan, need::either, 0x24, 0x65}, {0x09A91904, artisan, need::both, 0x24, 0x65},
        {0x09A9193C, artisan, need::either, 0x26, 0x67}, {0x09A919A4, artisan, need::both, 0x26, 0x67}, {0x09A919DC, artisan, need::either, 0x28, 0x69}, {0x09A91A44, artisan, need::both, 0x28, 0x69}, {0x09A91A7C, artisan, need::stage, 10}, {0x09A91AB4, artisan, need::stage, 11},
        {0x09A91AEC, artisan, need::stage, 12},
        // the guild
        {0x09A91FC0, manager, need::goal, 0x22}, {0x09A92070, manager, need::stage, 7}, {0x09A92140, manager, need::goal, 0x26}, {0x09A92230, manager, need::goal, 0x28}, {0x09A92340, manager, need::stage, 8}, {0x09A923E8, manager, need::stage, 9}, {0x09A92490, manager, need::stage, 10},
        {0x09A925C0, manager, need::stage, 11}, {0x09A92710, manager, need::stage, 12}, {0x09A92880, manager, need::stage, 14}, {0x09A92958, manager, need::guild}, {0x09A92A00, manager, need::guild_g},
        // Nekoht
        {0x09A914F4, nekoht, need::goal, 0x67}, {0x09A91544, nekoht, need::goal, 0x69}, {0x09A91594, nekoht, need::goal, 0x6B},
        // Peddling Granny
        {0x09A91714, granny, need::goal, 0x12},
    };

    struct feat_source {
        std::uint32_t call;
        game::villager giver;
        game::feat feat;
        std::optional<int> amount = {}; // where the code counts it
    };

    const feat_source feat_sources[] = {
        // goals 0x5A and 0x5B
        {0x09A916DC, granny, {alchemy, 18}}, {0x09A9174C, granny, {slain, 0x40}},
        // the points of every journey over 100 add up to 100
        {0x09A8FE8C, trenya, {points_spent, 10000}},
        // 0x08879470 counts a twentieth of the reward of a quest and gives for every 1000 with one hunter, 0x09A9A7A0 for every 2500 with all
        {0x09A91B90, manager, {rewards_with_one, 20000}, 2}, {0x09A91C04, manager, {rewards_with_one_further, 20000}, 1}, {0x09A91C84, manager, {rewards, 50000}}, {0x09A91D30, manager, {rewards_by_rank, 50000}},
        {0x09A91DF0, manager, {rewards_by_rank, 50000}}, {0x09A91EC4, manager, {rewards_by_rank, 50000}},
        // ten meals with so many cooks
        {0x09A92B44, kitchen, {meals, 2}}, {0x09A92BB8, kitchen, {meals, 3}}, {0x09A92C2C, kitchen, {meals, 4}}, {0x09A92CA0, kitchen, {meals, 5}},
        // 0x088511AC, the comrade another hunter raises
        {0x09A930C4, comrade, {comrade_level, 5}, 1}, {0x09A930C4, comrade, {comrade_level, 15}, 2}, {0x09A930C4, comrade, {comrade_level, 30}, 2}, {0x09A930C4, comrade, {comrade_level, 50}, 3},
        // 0x088510D4, one of the two
        {0x09A93140, comrade, {comrade_given, 10}, 1}, {0x09A93198, comrade, {comrade_given, 10}, 1},
    };

    constexpr std::uint32_t item_register = 5;
    constexpr std::uint32_t amount_register = 6;
    constexpr std::uint32_t most_before = 10;

    // the constant in a register at a call, from the instruction after it or the nearest one before it
    std::optional<int> argument(const game::loaded_module& lobby, const std::uint32_t call, const std::uint32_t target) {
        const auto sets = [&](const std::uint32_t address) {
            const std::uint32_t word = lobby.u32(address);
            return word >> 26 != 0 && (word >> 16 & 31) == target;
        };
        const auto number = [&](const std::uint32_t address) -> std::optional<int> {
            const std::uint32_t word = lobby.u32(address);
            return word >> 26 == 9 && (word >> 21 & 31) == 0 ? std::optional(game::constant_at(lobby, address)) : std::nullopt;
        };
        if (sets(call + 4)) {
            return number(call + 4);
        }
        for (std::uint32_t before = 1; before <= most_before; before++) {
            const std::uint32_t address = call - 4 * before;
            if (lobby.u32(address) >> 26 == 3) { // jal
                return std::nullopt;
            }
            if (sets(address)) {
                return number(address);
            }
        }
        return std::nullopt;
    }

    game::unlock unlock_of(const source& one, const game::progress_reader& progress) {
        const auto two = [&](const bool any) {
            game::unlock out = progress.after_goal(one.first);
            out.any = any;
            const game::unlock other = progress.after_goal(one.second);
            out.quests.insert(out.quests.end(), other.quests.begin(), other.quests.end());
            return out;
        };
        switch (one.what) {
            case need::goal: return progress.after_goal(one.first);
            case need::stage: return progress.after_stage(one.first);
            case need::either: return two(true);
            case need::both: return two(false);
            case need::guild: return progress.after_all_of_guild(3, 8);
            case need::guild_g: return progress.after_all_of_guild(9, 11);
        }
        throw std::logic_error("A need of a gift without quests");
    }
}

std::vector<game::gift> game::read_gifts(const loaded_module& lobby, const progress_reader& progress, const int item_count) {
    const auto item_at = [&](const std::uint32_t call) {
        if (lobby.u32(call) != (3U << 26 | (give_function & 0x0FFFFFFF) >> 2)) {
            throw std::runtime_error(std::format("Nothing is given at {:#x}", call));
        }
        const std::optional<int> item = argument(lobby, call, item_register);
        if (!item || *item < 1 || *item >= item_count) {
            throw std::runtime_error(std::format("What is given at {:#x} is no item of the game", call));
        }
        return *item;
    };
    // the amount is either in the code or in the table here
    const auto amount_at = [&](const std::uint32_t call, const std::optional<int> counted) {
        const std::optional<int> amount = argument(lobby, call, amount_register);
        if (amount.has_value() == counted.has_value()) {
            throw std::runtime_error(std::format("How much is given at {:#x} is not as expected", call));
        }
        return amount ? *amount : *counted;
    };
    std::vector<gift> out;
    for (const source& one : sources) {
        out.push_back({one.giver, item_at(one.call), amount_at(one.call, std::nullopt), unlock_of(one, progress), std::nullopt});
    }
    for (const feat_source& one : feat_sources) {
        out.push_back({one.giver, item_at(one.call), amount_at(one.call, one.amount), {}, one.feat});
    }
    std::ranges::stable_sort(out, {}, &gift::giver);
    return out;
}
