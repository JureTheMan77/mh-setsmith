#include "gift_reader.h"

#include <cstdint>
#include <format>
#include <stdexcept>

namespace {
    constexpr std::uint32_t give_function = 0x09A9A840; // (villager, item, amount)

    enum class need { goal, stage, either, both, guild, guild_g, other };

    // The call that gives it, in 0x09A90F90 and one in 0x09A8FE78, and what the villagers ask for before it. They are asked for in the functions
    // from 0x09A93520 on. The numbers are goals but for stage.
    struct source {
        std::uint32_t call;
        need what;
        int first = 0;
        int second = 0;
    };

    constexpr source sources[] = {
        // the village chief
        {0x09A911E4, need::goal, 0x0C}, {0x09A91234, need::goal, 0x0E}, {0x09A91284, need::goal, 0x10}, {0x09A912D4, need::goal, 0x12}, {0x09A91324, need::both, 0x12, 0x14}, {0x09A91374, need::goal, 0x16},
        // spheres and jewels
        {0x09A91784, need::stage, 2}, {0x09A917BC, need::stage, 3}, {0x09A917F4, need::stage, 4}, {0x09A9182C, need::stage, 5}, {0x09A91864, need::stage, 6}, {0x09A9189C, need::either, 0x24, 0x65}, {0x09A91904, need::both, 0x24, 0x65},
        {0x09A9193C, need::either, 0x26, 0x67}, {0x09A919A4, need::both, 0x26, 0x67}, {0x09A919DC, need::either, 0x28, 0x69}, {0x09A91A44, need::both, 0x28, 0x69}, {0x09A91A7C, need::stage, 10}, {0x09A91AB4, need::stage, 11},
        {0x09A91AEC, need::stage, 12},
        // the guild
        {0x09A91FC0, need::goal, 0x22}, {0x09A92070, need::stage, 7}, {0x09A92140, need::goal, 0x26}, {0x09A92230, need::goal, 0x28}, {0x09A92340, need::stage, 8}, {0x09A923E8, need::stage, 9}, {0x09A92490, need::stage, 10},
        {0x09A925C0, need::stage, 11}, {0x09A92710, need::stage, 12}, {0x09A92880, need::stage, 14}, {0x09A92958, need::guild}, {0x09A92A00, need::guild_g},
        // Nekoht
        {0x09A914F4, need::goal, 0x67}, {0x09A91544, need::goal, 0x69}, {0x09A91594, need::goal, 0x6B},
        // hunts, combinations, tickets of the Felynes and the Veggie Elder
        {0x09A916DC, need::other}, {0x09A91714, need::goal, 0x12}, {0x09A9174C, need::other}, {0x09A8FE8C, need::other}, {0x09A91B90, need::other}, {0x09A91C04, need::other}, {0x09A91C84, need::other}, {0x09A91D30, need::other},
        {0x09A91DF0, need::other}, {0x09A91EC4, need::other}, {0x09A92B44, need::other}, {0x09A92BB8, need::other}, {0x09A92C2C, need::other}, {0x09A92CA0, need::other}, {0x09A930C4, need::other}, {0x09A93140, need::other},
        {0x09A93198, need::other},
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

    std::optional<game::unlock> unlock_of(const source& one, const game::progress_reader& progress) {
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
            case need::other: return std::nullopt;
        }
        return std::nullopt;
    }
}

std::vector<game::gift> game::read_gifts(const loaded_module& lobby, const progress_reader& progress, const int item_count) {
    std::vector<gift> out;
    for (const source& one : sources) {
        if (lobby.u32(one.call) != (3U << 26 | (give_function & 0x0FFFFFFF) >> 2)) {
            throw std::runtime_error(std::format("Nothing is given at {:#x}", one.call));
        }
        const std::optional<int> item = argument(lobby, one.call, item_register);
        if (!item || *item < 1 || *item >= item_count) {
            throw std::runtime_error(std::format("What is given at {:#x} is no item of the game", one.call));
        }
        out.push_back({*item, argument(lobby, one.call, amount_register), unlock_of(one, progress)});
    }
    return out;
}
