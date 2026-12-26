#include "overlay.h"

#include <format>
#include <stdexcept>
#include <utility>

#include "../util/bytes.h"
#include "game_data.h"

game::overlay::overlay(std::string module, const std::string& name, const std::uint32_t load_address) : module(std::move(module)), load_address(load_address) {
    if (!is_overlay(this->module, name, load_address)) {
        throw std::runtime_error(std::format("The module is not the overlay {} loaded at {:#x}", name, load_address));
    }
}

std::size_t game::overlay::offset_of(const std::uint32_t address, const std::size_t length) const {
    if (address < load_address || !bytes::fits(module, address - load_address, length)) {
        throw std::runtime_error(std::format("The address {:#x} is outside the overlay", address));
    }
    return address - load_address;
}

int game::overlay::u8(const std::uint32_t address) const {
    return bytes::u8(module, offset_of(address, 1));
}

int game::overlay::s16(const std::uint32_t address) const {
    return static_cast<std::int16_t>(bytes::u16(module, offset_of(address, 2)));
}

std::uint32_t game::overlay::u32(const std::uint32_t address) const {
    return bytes::u32(module, offset_of(address, 4));
}
