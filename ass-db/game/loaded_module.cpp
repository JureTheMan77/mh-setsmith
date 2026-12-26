#include "loaded_module.h"

#include <bit>
#include <format>
#include <stdexcept>
#include <utility>

#include "../util/bytes.h"
#include "game_data.h"

namespace {
    // an address of the EBOOT minus this is its place in the file
    constexpr std::uint32_t eboot_base = 0x08801A4C;
}

game::loaded_module::loaded_module(std::string bytes, const std::uint32_t load_address) : bytes(std::move(bytes)), load_address(load_address) {}

game::loaded_module game::loaded_module::eboot(std::string bytes) {
    return {std::move(bytes), eboot_base};
}

game::loaded_module game::loaded_module::overlay(std::string bytes, const std::string& name, const std::uint32_t load_address) {
    if (!is_overlay(bytes, name, load_address)) {
        throw std::runtime_error(std::format("The module is not the overlay {} loaded at {:#x}", name, load_address));
    }
    return {std::move(bytes), load_address};
}

std::size_t game::loaded_module::offset_of(const std::uint32_t address, const std::size_t length) const {
    if (address < load_address || !bytes::fits(bytes, address - load_address, length)) {
        throw std::runtime_error(std::format("The address {:#x} is outside the program", address));
    }
    return address - load_address;
}

int game::loaded_module::u8(const std::uint32_t address) const {
    return bytes::u8(bytes, offset_of(address, 1));
}

int game::loaded_module::s16(const std::uint32_t address) const {
    return static_cast<std::int16_t>(u16(address));
}

int game::loaded_module::u16(const std::uint32_t address) const {
    return bytes::u16(bytes, offset_of(address, 2));
}

std::uint32_t game::loaded_module::u32(const std::uint32_t address) const {
    return bytes::u32(bytes, offset_of(address, 4));
}

float game::loaded_module::f32(const std::uint32_t address) const {
    return std::bit_cast<float>(u32(address));
}
