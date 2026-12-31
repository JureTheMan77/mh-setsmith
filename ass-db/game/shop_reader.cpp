#include "shop_reader.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <string>

#include "item_record.h"

namespace {
    // tables of pointers to lists of items
    constexpr std::uint32_t village_stocks = 0x09B01CE0;
    constexpr std::uint32_t traveller_offers = 0x09B01D08;
    constexpr std::uint32_t guild_stocks = 0x09B01D30;
    constexpr std::uint32_t points_stocks = 0x09B01D58;
    constexpr std::uint32_t list_end = 0xFFFF;
    constexpr std::size_t most_items = 200;

    // the stages from which on a stock after the first one is sold: 0x09A7B410, 0x09A7B568 and 0x09A7B6B0
    constexpr std::array village_stages = {2, 4, 5, 6, 7, 8, 10};
    constexpr std::array guild_stages = {2, 4, 5, 6, 7, 8, 11, 13};
    constexpr std::array points_stages = {2, 5, 0, 7, 10, 11, 14};
    constexpr int points_goal = 0x14; // for the 0 above

    // one of them comes by chance, the first one only at times. The last two are at half the price, 0x09A7AF48
    constexpr std::uint32_t offer_count = 5;
    constexpr std::uint32_t first_half_price = 3;

    using stock = std::vector<int>;

    stock read_stock(const game::loaded_module& lobby, const std::uint32_t table, const std::uint32_t number) {
        const std::uint32_t list = lobby.u32(table + 4 * number);
        stock out;
        for (std::uint32_t at = list; static_cast<std::uint32_t>(lobby.u16(at)) != list_end; at += 2) {
            if (out.size() == most_items) {
                throw std::runtime_error(std::format("The stock {} at {:#x} has no end", number, table));
            }
            out.push_back(lobby.u16(at));
        }
        return out;
    }

    void add_growing(const game::loaded_module& eboot, const game::loaded_module& lobby, const game::shop seller, const std::uint32_t table, const std::vector<game::unlock>& after, std::vector<game::shop_item>& out) {
        std::vector<stock> stocks;
        for (std::uint32_t number = 0; number < after.size(); number++) {
            stocks.push_back(read_stock(lobby, table, number));
        }
        for (std::size_t number = 1; number < stocks.size(); number++) {
            for (const int item : stocks[number - 1]) {
                if (!std::ranges::contains(stocks[number], item)) {
                    throw std::runtime_error(std::format("The stock {} at {:#x} has lost the item {}", number, table, item));
                }
            }
        }
        for (const int item : stocks.back()) {
            const auto first = std::ranges::find_if(stocks, [item](const stock& one) { return std::ranges::contains(one, item); });
            const int price = game::read_item_record(eboot, item).price;
            out.push_back({seller, item, price, price, after.at(static_cast<std::size_t>(first - stocks.begin())), false});
        }
    }

    void add_traveller(const game::loaded_module& eboot, const game::loaded_module& lobby, std::vector<game::shop_item>& out) {
        std::vector<stock> offers;
        stock all;
        for (std::uint32_t number = 0; number < offer_count; number++) {
            offers.push_back(read_stock(lobby, traveller_offers, number));
            std::ranges::copy_if(offers.back(), std::back_inserter(all), [&](const int item) { return !std::ranges::contains(all, item); });
        }
        for (const int item : all) {
            const auto has = [item](const stock& one) { return std::ranges::contains(one, item); };
            const auto half = offers.begin() + first_half_price;
            const int price = game::read_item_record(eboot, item).price;
            const bool full = std::any_of(offers.begin(), half, has);
            const bool halved = std::any_of(half, offers.end(), has);
            out.push_back({game::shop::traveller, item, full ? price : price / 2, halved ? price / 2 : price, {}, !std::ranges::all_of(offers, has)});
        }
    }
}

std::vector<game::shop_item> game::read_shops(const loaded_module& eboot, const loaded_module& lobby, const progress_reader& progress) {
    const auto after = [&](const auto& stages) {
        std::vector<unlock> out(1);
        for (const int stage : stages) {
            out.push_back(stage == 0 ? progress.after_goal(points_goal) : progress.after_stage(stage));
        }
        return out;
    };
    std::vector<shop_item> out;
    add_growing(eboot, lobby, shop::village, village_stocks, after(village_stages), out);
    add_growing(eboot, lobby, shop::guild, guild_stocks, after(guild_stages), out);
    add_traveller(eboot, lobby, out);
    add_growing(eboot, lobby, shop::points, points_stocks, after(points_stages), out);
    return out;
}
