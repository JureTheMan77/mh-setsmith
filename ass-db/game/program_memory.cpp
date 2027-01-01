#include "program_memory.h"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

namespace {
    bool is_in(const game::loaded_module& module, const std::uint32_t address) {
        return address >= module.get_address() && address - module.get_address() < module.get_bytes().size();
    }
}

game::program_memory::program_memory(std::vector<const loaded_module*> modules) : modules(std::move(modules)) {}

bool game::program_memory::holds(const std::uint32_t address) const {
    return std::ranges::any_of(modules, [address](const loaded_module* const one) { return is_in(*one, address); });
}

int game::program_memory::u8(const std::uint32_t address) const {
    return at(address).u8(address);
}

int game::program_memory::u16(const std::uint32_t address) const {
    return at(address).u16(address);
}

std::uint32_t game::program_memory::u32(const std::uint32_t address) const {
    return at(address).u32(address);
}

float game::program_memory::f32(const std::uint32_t address) const {
    return at(address).f32(address);
}

const game::loaded_module& game::program_memory::at(const std::uint32_t address) const {
    const auto found = std::ranges::find_if(modules, [address](const loaded_module* const one) { return is_in(*one, address); });
    if (found == modules.end()) {
        throw std::runtime_error(std::format("No module is at {:#x}", address));
    }
    return **found;
}
