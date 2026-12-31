#include "veggie_reader.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <stdexcept>

#include "map_reader.h"

namespace {
    // 0x09AF7200 takes the list of a map, those by day and night share one
    constexpr std::uint32_t trades = 0x09BD2E58;
    constexpr std::uint32_t list_length = 0x290;
    constexpr std::uint32_t trade_length = 6;
    const std::array<std::vector<int>, 7> maps = {{{2, 16}, {3, 17}, {4, 18}, {6, 20}, {11, 21}, {26}, {28}}};

    // 0x088714F0: the room, three coordinates and where he looks, twelve rooms in each of the two tables
    constexpr std::array<std::uint32_t, 2> places = {0x089A53FC, 0x089A54EC};
    constexpr std::uint32_t place_length = 20;
    constexpr std::uint32_t rooms_with_him = 12;

    constexpr std::uint32_t gifts = 0x09BD4048;
    constexpr int list_end = 0xFFFF;

    int item_at(const game::loaded_module& task, const std::uint32_t address, const int item_count) {
        const int item = task.u16(address);
        if (item < 1 || item >= item_count) {
            throw std::runtime_error(std::format("The Veggie Elder has the item {} at {:#x}, which the game does not have", item, address));
        }
        return item;
    }
}

std::vector<game::veggie_trade> game::read_veggie_trades(const loaded_module& task, const int item_count) {
    std::vector<veggie_trade> out;
    for (std::uint32_t list = 0; list < maps.size(); list++) {
        const std::uint32_t start = trades + list_length * list;
        for (const int map : maps[list]) {
            for (std::uint32_t at = start; task.u16(at) != list_end; at += trade_length) {
                if (at + trade_length > start + list_length) {
                    throw std::runtime_error(std::format("The trades of the Veggie Elder on map {} have no end", map));
                }
                out.push_back({map, item_at(task, at, item_count), item_at(task, at + 2, item_count), item_at(task, at + 4, item_count)});
            }
        }
    }
    return out;
}

std::vector<game::veggie_spot> game::read_veggie_spots(const loaded_module& eboot, const loaded_module& sub, const std::vector<map_sheet>& sheets) {
    std::vector<veggie_spot> out;
    for (const std::uint32_t table : places) {
        for (std::uint32_t at = table; at < table + rooms_with_him * place_length; at += place_length) {
            const int room = eboot.u16(at);
            const auto map = std::ranges::find_if(sheets, [room](const map_sheet& one) { return std::ranges::contains(one.areas, room, &map_area::room); });
            if (map == sheets.end()) {
                throw std::runtime_error(std::format("The Veggie Elder is in the room {:#x}, which no map has", room));
            }
            const int area = static_cast<int>(std::ranges::find(map->areas, room, &map_area::room) - map->areas.begin());
            out.push_back({map->number, area, spot_of(eboot, sub, *map, area, eboot.f32(at + 4), eboot.f32(at + 12))});
        }
    }
    return out;
}

game::chance_list game::read_veggie_gifts(const loaded_module& task, const int item_count) {
    chance_list out;
    for (std::uint32_t at = gifts; task.u16(at) != list_end; at += 4) {
        out.push_back({item_at(task, at + 2, item_count), 1, task.u16(at)});
    }
    check_chances(out, item_count, "the gifts of the Veggie Elder");
    return out;
}
