#include "monster_program.h"

#include <algorithm>
#include <format>
#include <initializer_list>
#include <set>
#include <stdexcept>
#include <utility>

namespace {
    constexpr std::uint32_t group_count = 24;
    constexpr std::uint32_t longest_group = 1024;
    constexpr std::size_t most_commands = 4000;

    constexpr int into_a_room = 3; // of the orders

    // groups of scripts
    constexpr std::size_t parts = 1;
    constexpr std::size_t inner_parts = 9;
    constexpr std::size_t first_way = 15;

    // as 0x09AB2A28 counts them, 0 for what is no command
    std::uint32_t length_at(const game::program_memory& memory, const std::uint32_t at) {
        const int code = memory.u8(at);
        // by the next byte, two bytes after the last one of the list
        const auto by_form = [&](const std::initializer_list<std::uint32_t> lengths) {
            const auto form = static_cast<std::size_t>(memory.u8(at + 1));
            return form < lengths.size() ? lengths.begin()[form] : 2;
        };
        switch (code) {
            case 0x00: case 0x04: case 0x10: case 0x11: case 0x12: case 0x13: case 0x18: case 0x19: case 0x1E: case 0x25: case 0x2D: case 0x30: case 0x31: case 0x4B: case 0x4C: case 0x4D:
            case 0x52: case 0x53: case 0x58: case 0x5F: case 0x61: case 0x65: case 0x68: case 0x7B: case 0x84: case 0x92: case 0x93:
                return 1;
            case 0x01: case 0x02: case 0x03: case 0x07: case 0x08: case 0x09: case 0x0A: case 0x0D: case 0x16: case 0x1F: case 0x21: case 0x26: case 0x28: case 0x29: case 0x2A: case 0x2E: case 0x2F:
            case 0x35: case 0x38: case 0x39: case 0x3A: case 0x3B: case 0x3C: case 0x40: case 0x41: case 0x43: case 0x44: case 0x45: case 0x47: case 0x48: case 0x49: case 0x4A: case 0x4E: case 0x4F:
            case 0x50: case 0x51: case 0x54: case 0x55: case 0x59: case 0x5B: case 0x5C: case 0x5D: case 0x60: case 0x62: case 0x66: case 0x67: case 0x77: case 0x7C: case 0x7D: case 0x81:
            case 0x90: case 0x91: case 0x99: case 0xFF:
                return 2;
            case 0x0C: case 0x1A: case 0x82: case 0x86:
                return 3;
            case 0x05: case 0x3F:
                return 4;
            case 0x17:
                return 5;
            case 0x0F:
                return 6;
            case 0x06:
                return memory.u8(at + 1) == into_a_room ? 5 : 4;
            case 0x0B: case 0x14: case 0x1B: case 0x22: case 0x24: case 0x32: case 0x36: case 0x42: case 0x5A: case 0x5E: case 0x63: case 0x64: case 0x69: case 0x71:
                return by_form({3});
            case 0x0E: case 0x2B: case 0x34: case 0x3D: case 0x46: case 0x78: case 0x87:
                return by_form({4});
            case 0x83:
                return by_form({5});
            case 0x1C: case 0x1D: case 0x20: case 0x27: case 0x2C: case 0x33: case 0x56: case 0x57: case 0x70: case 0x75: case 0x76: case 0x7A: case 0x7E:
                return by_form({6, 3});
            case 0x94:
                return by_form({5, 3});
            case 0x79:
                return by_form({7, 3});
            case 0x15: case 0x3E:
                return by_form({7, 4});
            // the branches of a draw have a number each
            case 0x80: case 0x85: {
                const int branch = memory.u8(at + 1);
                return branch == 0xFF ? 2 : branch > 0 ? 3 : code == 0x80 ? 6 : 7;
            }
            default:
                return 0;
        }
    }
}

game::monster_program::monster_program(program_memory memory, const std::uint32_t address) : memory(std::move(memory)) {
    for (std::uint32_t group = 0; group < group_count; group++) {
        const std::uint32_t at = this->memory.u32(address + 4 * group);
        groups.push_back(this->memory.holds(at) ? at : 0);
    }
    groups.push_back(address); // the scripts of the last group end there
}

std::vector<game::program_command> game::monster_program::script(const script_name& name) const {
    if (name.group >= group_count || groups[name.group] == 0) {
        return {};
    }
    // a group ends where another one begins
    const std::uint32_t begin = groups[name.group];
    std::uint32_t end = begin + 4 * longest_group;
    for (const std::uint32_t other : groups) {
        if (other > begin) {
            end = std::min(end, other);
        }
    }
    const std::uint32_t place = begin + 4 * static_cast<std::uint32_t>(name.number);
    if (place >= end || !memory.holds(place) || !memory.holds(memory.u32(place))) {
        return {};
    }
    std::vector<program_command> out;
    std::uint32_t at = memory.u32(place);
    do {
        if (out.size() == most_commands) {
            throw std::runtime_error(std::format("The script {} of group {} has no end", name.number, name.group));
        }
        program_command& command = out.emplace_back();
        const std::uint32_t length = length_at(memory, at);
        // Gypceros calls one more than its list has, the lists of its paths come after it
        if (length == 0) {
            return {};
        }
        for (std::uint32_t byte = 0; byte < length; byte++) {
            command.push_back(memory.u8(at + byte));
        }
        at += length;
    } while (out.back().front() != 0);
    return out;
}

bool game::monster_program::uses(const int code) const {
    std::vector<script_name> open;
    for (std::size_t number = 0; number < most_first_scripts; number++) {
        open.push_back({first_group, number});
    }
    std::set<script_name> known(open.begin(), open.end());
    while (!open.empty()) {
        const script_name name = open.back();
        open.pop_back();
        for (const program_command& command : script(name)) {
            if (command.front() == code) {
                return true;
            }
            if (const std::optional<script_name> called = called_by(command); called && known.insert(*called).second) {
                open.push_back(*called);
            }
        }
    }
    return false;
}

std::optional<game::script_name> game::called_by(const program_command& command) {
    switch (command.front()) {
        case 0x81:
            return script_name{parts, static_cast<std::size_t>(command[1])};
        case 0x16:
            return script_name{inner_parts, static_cast<std::size_t>(command[1])};
        case 0x82:
            return script_name{first_way + static_cast<std::size_t>(command[1]), static_cast<std::size_t>(command[2])};
        default:
            return std::nullopt;
    }
}
