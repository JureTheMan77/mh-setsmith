#include "hunter_block.h"

#include <array>
#include <cstdint>

#include "common/string_tools.h"
#include "save_error.h"

namespace {
    constexpr std::array<std::size_t, 3> block_offsets = {0xB60, 0x6BC60, 0xD6D60};
    constexpr std::size_t block_size = 0x6B100;
    constexpr std::size_t name_at = 0x4A0;
    constexpr std::size_t name_units = 8;
    // 0 for a male hunter, anything else female
    constexpr std::size_t sex_at = 0x4B3;
    constexpr std::size_t level_at = 0x4B8;
    constexpr std::size_t item_box_at = 0x3428;
    constexpr std::size_t pouch_at = 0x43C8;
    constexpr std::size_t pouch_entries = 24;
    constexpr std::size_t equipment_at = 0x548;
    constexpr std::size_t equipment_entry = 12;
    constexpr std::size_t money_at = 0x696F0;
    // one bit per item the hunter has ever had, two of them each add a page of 100 to both boxes
    constexpr std::size_t obtained_bits = 0x6AC54;
    constexpr unsigned most_items = 0x800;
    // one bit per quest, in the order of the table at 0x08999158 of EBOOT.BIN
    constexpr std::size_t cleared_bits = 0x4428;
    constexpr unsigned quest_bits = 504;
    constexpr std::array<unsigned, 2> page_items = {0x33D, 0x33E};

    unsigned u8(const std::string& block, const std::size_t at) {
        return static_cast<unsigned char>(block.at(at));
    }

    unsigned u16(const std::string& block, const std::size_t at) {
        return u8(block, at) | u8(block, at + 1) << 8;
    }

    // UTF-16LE up to the first zero; a lone surrogate becomes U+FFFD
    std::string name_of(const std::string& block) {
        std::string out;
        for (std::size_t unit = 0; unit < name_units; unit++) {
            const std::uint32_t code = u16(block, name_at + 2 * unit);
            if (code == 0) {
                break;
            }
            if (code >= 0xD800 && code < 0xDC00 && unit + 1 < name_units) {
                const std::uint32_t low = u16(block, name_at + 2 * (unit + 1));
                if (low >= 0xDC00 && low < 0xE000) {
                    util::string_tools::append_utf8(out, 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00));
                    unit++;
                    continue;
                }
            }
            util::string_tools::append_utf8(out, code >= 0xD800 && code < 0xE000 ? 0xFFFD : code);
        }
        return out;
    }

    std::set<int> bits_of(const std::string& block, const std::size_t at, const unsigned first, const unsigned end) {
        std::set<int> out;
        for (unsigned bit = first; bit < end; bit++) {
            if (((u8(block, at + (bit >> 3)) >> (bit & 7)) & 1) != 0) {
                out.insert(static_cast<int>(bit));
            }
        }
        return out;
    }

    std::size_t capacity_of(const std::set<int>& obtained) {
        std::size_t pages = 8;
        for (const unsigned item : page_items) {
            pages += obtained.contains(static_cast<int>(item)) ? 1 : 0;
        }
        return pages * 100;
    }

    std::vector<std::pair<int, int>> items_at(const std::string& block, const std::size_t at, const std::size_t entries) {
        std::vector<std::pair<int, int>> out;
        for (std::size_t entry = 0; entry < entries; entry++) {
            const int item = static_cast<int>(u16(block, at + 4 * entry));
            const int count = static_cast<int>(u16(block, at + 4 * entry + 2));
            if (item != 0 && count != 0) {
                out.emplace_back(item, count);
            }
        }
        return out;
    }

    std::vector<save_game::box_entry> equipment_of(const std::string& block, const std::size_t entries) {
        std::vector<save_game::box_entry> out;
        for (std::size_t entry = 0; entry < entries; entry++) {
            const std::size_t at = equipment_at + equipment_entry * entry;
            if (u8(block, at) == 0) {
                continue;
            }
            std::vector<int> decorations;
            for (std::size_t slot = 0; slot < 3; slot++) {
                if (const unsigned item = u16(block, at + 6 + 2 * slot); item != 0) {
                    decorations.push_back(static_cast<int>(item));
                }
            }
            out.emplace_back(static_cast<int>(u8(block, at + 1)), static_cast<int>(u16(block, at + 2)), static_cast<int>(u16(block, at + 4)), std::move(decorations));
        }
        return out;
    }
}

std::vector<save_game::hunter_block> save_game::hunters_of(const unlocked_save& save) {
    const std::string& data = save.get_data();
    if (data.size() < block_offsets.back() + block_size) {
        throw save_error(save_error::reason::not_a_save);
    }
    std::vector<hunter_block> out;
    for (std::size_t slot = 0; slot < block_offsets.size(); slot++) {
        const std::string block = data.substr(block_offsets.at(slot), block_size);
        std::set<int> obtained = bits_of(block, obtained_bits, 1, most_items);
        const std::size_t capacity = capacity_of(obtained);
        const int money = static_cast<int>(u16(block, money_at) | u16(block, money_at + 2) << 16);
        out.emplace_back(static_cast<int>(slot), name_of(block), money, items_at(block, item_box_at, capacity), items_at(block, pouch_at, pouch_entries),
                         equipment_of(block, capacity), u8(block, sex_at) == 0 ? search_logic::hunter_sex::male : search_logic::hunter_sex::female,
                         std::move(obtained), static_cast<int>(u16(block, level_at)), bits_of(block, cleared_bits, 0, quest_bits));
    }
    return out;
}
