#include "map_reader.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <format>
#include <map>
#include <stdexcept>

namespace {
    // how many rooms a map has and where their numbers are
    constexpr std::uint32_t room_lists = 0x09CDF678;
    constexpr std::uint32_t room_list = 8;
    constexpr std::uint32_t most_rooms = 30;
    // a room starts with where its corner is on the map
    constexpr std::uint32_t rooms = 0x09CD9EB0;
    constexpr std::uint32_t room_length = 32;

    // by map: the picture, how much of it the map takes and how large the map is
    constexpr std::uint32_t pictures = 0x089389D4;
    constexpr std::uint32_t shares = 0x08935FC4;
    constexpr std::uint32_t sizes = 0x08935DC4;
    // 0x0883F0E8 draws the pictures of 160 by 160 this large
    constexpr double drawn_size = 150;

    // the game has no maps 24 and 25
    constexpr std::array<int, game::map_count> numbers = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 26, 27, 28, 29, 30, 31};

    // what is where on the picture of the Tower does not fit its rooms
    constexpr std::array uncharted = {14, 15};

    constexpr int hidden = -1;

    // The numbers of the areas after the camp. The game has them only drawn on the pictures, they were read from there. A map that is not here has them in its own order.
    const std::map<int, std::vector<int>>& read_labels() {
        static const std::vector<int> desert{2, 7, 3, 6, 5, 1, 4, 8, 9, 10, hidden};
        static const std::vector<int> swamp{1, 2, 3, 9, 8, 6, 5, 7, 4, hidden};
        static const std::vector<int> volcano{4, 5, 1, 2, 3, 7, 6, 8, hidden, 9, 10};
        static const std::vector<int> jungle{1, 2, 3, 4, 5, 9, 8, 7, 6, 10};
        static const std::vector<int> mountains{4, 5, 3, 2, 7, 8, 1, 6, hidden};
        static const std::vector<int> old_wide{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, hidden};
        static const std::vector<int> old_small{1, 2, 3, 4, 5, 6, 7, 8, hidden};
        static const std::map<int, std::vector<int>> out{{3, desert}, {17, desert}, {4, swamp}, {18, swamp}, {5, volcano}, {19, volcano}, {6, jungle}, {20, jungle}, {11, mountains}, {21, mountains},
                                                         {12, {3, 1, 2}}, {27, old_wide}, {28, old_wide}, {29, old_small}, {30, old_small}, {31, old_small}};
        return out;
    }

    double f32(const game::loaded_module& module, const std::uint32_t at) {
        return static_cast<double>(std::bit_cast<float>(module.u32(at)));
    }

    std::vector<int> rooms_of(const game::loaded_module& sub, const int map) {
        const std::uint32_t at = room_lists + room_list * static_cast<std::uint32_t>(map);
        const std::uint32_t count = sub.u32(at);
        if (count == 0 || count > most_rooms) {
            throw std::runtime_error(std::format("Map {} has {} rooms", map, count));
        }
        const std::uint32_t list = sub.u32(at + 4);
        std::vector<int> out;
        for (std::uint32_t number = 0; number < count; number++) {
            out.push_back(sub.u16(list + 2 * number));
        }
        return out;
    }

    std::vector<game::map_area> areas_of(const game::loaded_module& sub, const int map) {
        const std::vector<int> own_rooms = rooms_of(sub, map);
        const auto labels = read_labels().find(map);
        if (labels != read_labels().end() && labels->second.size() + 1 != own_rooms.size()) {
            throw std::runtime_error(std::format("Map {} has {} areas and not {}", map, own_rooms.size(), labels->second.size() + 1));
        }
        std::vector<game::map_area> out;
        for (std::size_t area = 0; area < own_rooms.size(); area++) {
            const int label = area == 0 || labels == read_labels().end() ? static_cast<int>(area) : labels->second.at(area - 1);
            out.push_back({own_rooms[area], label == hidden ? std::nullopt : std::optional(label)});
        }
        return out;
    }
}

std::vector<game::map_sheet> game::read_maps(const loaded_module& eboot, const loaded_module& sub, const std::vector<std::string>& names) {
    if (names.size() != numbers.size()) {
        throw std::invalid_argument(std::format("{} names for {} maps", names.size(), numbers.size()));
    }
    std::vector<map_sheet> out;
    for (std::size_t place = 0; place < numbers.size(); place++) {
        const int number = numbers.at(place);
        // the game counts the index entry that DATA.BIN starts with
        const std::size_t picture = eboot.u32(pictures + 4 * static_cast<std::uint32_t>(number)) - 1;
        out.push_back({number, names[place], picture, areas_of(sub, number), !std::ranges::contains(uncharted, number)});
    }
    return out;
}

std::optional<game::picture_spot> game::spot_of(const loaded_module& eboot, const loaded_module& sub, const map_sheet& map, const int area, const double x, const double z) {
    const map_area& place = map.areas.at(static_cast<std::size_t>(area));
    if (!map.charted || !place.label) {
        return std::nullopt;
    }
    const auto number = static_cast<std::uint32_t>(map.number);
    const std::uint32_t room = rooms + room_length * static_cast<std::uint32_t>(place.room);
    const double share = f32(eboot, shares + 4 * number);
    const auto on_picture = [&](const double corner, const double inside, const double size) { return ((1 - share) / 2 + (corner + inside) * share / size) * drawn_size; };
    return picture_spot{on_picture(f32(sub, room), x, f32(eboot, sizes + 8 * number)), on_picture(f32(sub, room + 4), z, f32(eboot, sizes + 8 * number + 4))};
}

void game::settle_spots(const loaded_module& eboot, const loaded_module& sub, const std::vector<map_sheet>& maps, quest& one) {
    const auto map = std::ranges::find(maps, one.map, &map_sheet::number);
    if (map == maps.end()) {
        throw std::runtime_error(std::format("Quest {} is on the unknown map {}", one.id, one.map));
    }
    for (quest_creature& creature : one.creatures) {
        creature.spot = spot_of(eboot, sub, *map, creature.area, creature.x, creature.z);
    }
    for (quest_point& point : one.points) {
        point.spot = spot_of(eboot, sub, *map, point.area, point.x, point.z);
    }
}
