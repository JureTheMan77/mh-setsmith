#include "map_reader.h"

#include <cstdint>
#include <format>
#include <stdexcept>

namespace {
    // how many rooms a map has and where their numbers are
    constexpr std::uint32_t room_lists = 0x09CDF678;
    constexpr std::uint32_t room_list = 8;
    constexpr std::uint32_t most_rooms = 30;
}

std::vector<int> game::rooms_of(const loaded_module& sub, const int map) {
    const std::uint32_t at = room_lists + room_list * static_cast<std::uint32_t>(map);
    const std::uint32_t count = sub.u32(at);
    if (count == 0 || count > most_rooms) {
        throw std::runtime_error(std::format("Map {} has {} rooms", map, count));
    }
    const std::uint32_t numbers = sub.u32(at + 4);
    std::vector<int> out;
    for (std::uint32_t number = 0; number < count; number++) {
        out.push_back(sub.u16(numbers + 2 * number));
    }
    return out;
}
