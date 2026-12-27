#include "combination_reader.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <stdexcept>

namespace {
    // 0x0885B5B0 looks a pair up: the row of the smaller item says how many records it has and which is the first
    constexpr std::uint32_t row_table = 0x089A1F28;
    constexpr std::uint32_t record_table = 0x089A1870;
    constexpr std::uint32_t record_size = 10;
    constexpr std::uint32_t record_count = 172;
    constexpr int alchemy_flag = 1;

    constexpr std::uint32_t chance_table = 0x089A2BF8;
    constexpr int chance_count = 7;
    // by the kind of the amount: the first amount, then the percent of it and of each larger one
    constexpr std::uint32_t amount_table = 0x089A2BD4;
    constexpr int amount_kinds = 7;

    struct amounts {
        int least;
        int most;
    };

    amounts read_amounts(const game::loaded_module& eboot, const std::uint32_t kind) {
        const std::uint32_t at = eboot.u32(amount_table + 4 * kind);
        const int least = eboot.u8(at);
        int most = least - 1;
        for (int percent = 0; percent < 100; most++) {
            const int more = eboot.u8(at + static_cast<std::uint32_t>(most - least) + 2);
            if (more == 0 || percent + more > 100) {
                throw std::runtime_error(std::format("The chances of amount {} of a combination do not make 100 percent", kind));
            }
            percent += more;
        }
        return {least, most};
    }
}

std::vector<game::combination> game::read_combinations(const loaded_module& eboot, const int item_count) {
    std::vector<combination> out;
    for (int item = 1; item < item_count; item++) {
        const std::uint32_t row = row_table + 2 * static_cast<std::uint32_t>(item);
        const std::uint32_t count = static_cast<std::uint32_t>(eboot.u8(row));
        const std::uint32_t first = static_cast<std::uint32_t>(eboot.u8(row + 1));
        for (std::uint32_t number = first; number < first + count; number++) {
            const std::uint32_t at = record_table + number * record_size;
            const int second = eboot.u16(at);
            const int result = eboot.u16(at + 2);
            const int chance = eboot.u8(at + 4);
            const int amount = eboot.u8(at + 5);
            // the records stand in the order of their items, so none is read twice or left out
            if (number != out.size() || second < item || second >= item_count || result < 1 || result >= item_count || chance >= chance_count || amount >= amount_kinds) {
                throw std::runtime_error(std::format("Combination {} of item {} is none the game can have", number, item));
            }
            const auto [least, most] = read_amounts(eboot, static_cast<std::uint32_t>(amount));
            out.push_back({item, second, result, eboot.u8(chance_table + static_cast<std::uint32_t>(chance)), least, most, (eboot.u8(at + 7) & alchemy_flag) != 0});
        }
    }
    if (out.size() != record_count) {
        throw std::runtime_error(std::format("The game has {} combinations instead of {}", out.size(), record_count));
    }
    return out;
}
