#include "clear_bits.h"

#include <cstdint>
#include <format>
#include <stdexcept>

namespace {
    // the numbers of the quests, the place of each is its bit
    constexpr std::uint32_t numbers_table = 0x08999158;
    constexpr int end_mark = 60000;
    constexpr int most = 1024;
}

std::map<int, int> game::read_clear_bits(const loaded_module& eboot) {
    std::map<int, int> out;
    for (int bit = 0; bit < most; bit++) {
        const int number = eboot.u16(numbers_table + 2 * static_cast<std::uint32_t>(bit));
        if (number == end_mark) {
            return out;
        }
        if (!out.emplace(number, bit).second) {
            throw std::runtime_error(std::format("Quest {} has two bits for being cleared", number));
        }
    }
    throw std::runtime_error("The table of the bits of the cleared quests has no end");
}
