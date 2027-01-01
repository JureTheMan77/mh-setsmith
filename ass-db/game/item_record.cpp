#include "item_record.h"

#include <cstdint>

namespace {
    // a record: rarity from 0 on, how many are carried, the price and what the shop pays
    constexpr std::uint32_t records = 0x0899A238;
    constexpr std::uint32_t record_length = 24;
    constexpr std::uint32_t rarity_at = 2;
    constexpr std::uint32_t carry_at = 3;
    constexpr std::uint32_t kind_at = 4;
    constexpr std::uint8_t account_item = 2; // the game turns it into money and points after the quest
    constexpr std::uint32_t price_at = 0x0C;
    constexpr std::uint32_t sell_price_at = 0x10;
}

game::item_record game::read_item_record(const loaded_module& eboot, const int item) {
    const std::uint32_t at = records + record_length * static_cast<std::uint32_t>(item);
    const int sell_price = static_cast<int>(eboot.u32(at + sell_price_at));
    // 0x08876F38 pays the same number of both
    const int pokke_points = (eboot.u8(at + kind_at) & account_item) != 0 ? sell_price : 0;
    return {eboot.u8(at + rarity_at) + 1, eboot.u8(at + carry_at), static_cast<int>(eboot.u32(at + price_at)), sell_price, pokke_points};
}
