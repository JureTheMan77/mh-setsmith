#include "area_ground.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <utility>

#include "../util/bytes.h"

namespace {
    constexpr std::size_t first_mesh = 5755; // by area
    constexpr std::size_t first_program = 5489;
    constexpr std::uint32_t program_address = 0x09D5DF80;

    // the file of an area: how many parts, then where each begins and how long it is
    constexpr std::uint32_t mesh_part = 5;
    constexpr std::uint32_t most_parts = 8;

    constexpr std::array giants = {7, 50, 55, 58};
}

game::area_ground game::read_ground(const subfile_reader& files, const int area) {
    const auto number = static_cast<std::size_t>(area);
    const std::string file = files(first_mesh + number);
    const std::uint32_t parts = bytes::u32(file, 0);
    const std::uint32_t start = bytes::u32(file, 4 + 8 * mesh_part);
    const std::uint32_t length = bytes::u32(file, 8 + 8 * mesh_part);
    if (parts <= mesh_part || parts > most_parts || length == 0 || !bytes::fits(file, start, length)) {
        throw std::runtime_error(std::format("The file of area {} has no ground", area));
    }
    return {file.substr(start, length), loaded_module::overlay(files(first_program + number), std::format("stage{:03}.ovl", area), program_address)};
}

bool game::can_be_followed(const int kind) {
    return !std::ranges::contains(giants, kind);
}
