#include "game_data.h"

#include <format>
#include <stdexcept>

#include "../util/bytes.h"

namespace {
    constexpr size_t stage_count = 4;
    constexpr size_t entry_size = 4;
    constexpr std::uint16_t end_mark = 0xFFFF;
}

bool game::is_overlay(const std::string& module, const std::string& name, const std::uint32_t load_address) {
    constexpr size_t name_at = 32;
    if (module.size() < name_at + name.size() + 1) {
        return false;
    }
    return module.compare(0, 4, "MWo3") == 0 && bytes::u32(module, 8) == load_address && module.compare(name_at, name.size() + 1, name.c_str(), name.size() + 1) == 0;
}

std::vector<std::vector<game::shop_entry>> game::felyne_lists(const std::string& module, const size_t pointer_table, const std::uint32_t load_address) {
    std::vector<std::vector<shop_entry>> out;
    for (size_t stage = 0; stage < stage_count; stage++) {
        const std::uint32_t pointer = bytes::u32(module, pointer_table + stage * 4);
        if (pointer < load_address || pointer - load_address >= module.size()) {
            throw std::runtime_error(std::format("The Felyne list of stage {} points outside the module", stage));
        }
        std::vector<shop_entry> entries;
        for (size_t at = pointer - load_address;; at += entry_size) {
            if (!bytes::fits(module, at, entry_size)) {
                throw std::runtime_error(std::format("The Felyne list of stage {} runs past the end of the module", stage));
            }
            if (bytes::u16(module, at) == end_mark) {
                break;
            }
            entries.push_back({bytes::u8(module, at), bytes::u16(module, at + 2)});
        }
        out.push_back(std::move(entries));
    }
    return out;
}
