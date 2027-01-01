#include "nest_reader.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <utility>

#include "../util/bytes.h"
#include "monster_program.h"
#include "program_memory.h"
#include "sleep_orders.h"

namespace {
    using game::program_memory;

    // fields of the record of a kind
    constexpr std::uint32_t kind_record = 0x1D0;
    constexpr std::uint32_t needs_of_kind = 0x09BB3D72;
    constexpr std::uint32_t places_of_kind = 0x09BB3D78;
    constexpr std::uint32_t neighbours_of_kind = 0x09BB3D7C;
    constexpr std::uint32_t programs_of_kind = 0x09BB3D84;

    // What makes a monster flee, the first need is that of little health. 0x09ACE870 decides it, 0 is never.
    constexpr std::uint32_t needs = 0x09BC7CF8;
    constexpr std::uint32_t need_length = 8;

    // the other room of a pair of day and night, and which of them the night has
    constexpr std::uint32_t nights = 0x09CDF778; // by map
    constexpr std::uint32_t is_night = 0x09CDFF78; // by room
    constexpr std::uint32_t other_rooms = 0x09CE0190;
    constexpr int nothing = 0xFFFF;

    constexpr std::uint32_t rooms = 0x09CD9EB0;
    constexpr std::uint32_t room_length = 32;
    constexpr std::uint32_t size_of_room = 16;

    constexpr std::uint32_t most_rows = 0x10B; // as 0x09ACCFD8 and 0x09AB96D0 count them
    constexpr std::uint32_t most_neighbours = 8;
    constexpr std::uint32_t any_choice = 0xFFFFFFFF;

    // questions of the programs
    constexpr int by_need = 0x1D;
    constexpr int by_family = 0x2C;
    constexpr int by_neighbours = 0x56;
    constexpr int by_quest = 0x75;
    constexpr int go_towards_room = 0x1A;

    // fields of the monster in the quest
    constexpr std::size_t quest_choice = 0x6;
    constexpr std::size_t neighbour_choice = 0x18;

    // the program of a kind by the map, as in 0x09AB5D90
    const std::vector<std::vector<int>> maps_of_programs = {{0, 1}, {2, 16}, {3, 17}, {4, 18}, {5, 19}, {6, 20}, {7}, {8, 23}, {9, 10, 13, 22, 24, 25}, {11, 21}, {12}, {14, 15}, {26}, {27}, {28}, {29}, {30, 31}};

    // The actions that end in 0x09ACA898, where the monster falls asleep, by the first of the family.
    const std::map<int, std::set<int>> sleeping_actions = {
        {1, {0x12}}, {6, {0x12}}, {8, {0x12}}, {11, {0x12}}, {14, {0x12}}, {15, {0x12}}, {17, {0x12}}, {20, {0x12}}, {22, {0x12}}, {26, {0x12}}, {40, {0x12}}, {59, {0x12}}, {68, {0x12}}, {82, {0x12}},
        {48, {0x0D}}, {67, {0x0D}}, {51, {0x03}}, {52, {0x03}}, {53, {0x03}}, {54, {0x09}}, {64, {0x09}}, {65, {0x09}}, {75, {0x0D, 0x1C}}, {81, {0x0D, 0x1C}}};

    using neighbour_map = std::map<int, std::vector<int>>;

    class nest_search {
    public:
        nest_search(const game::code_modules& modules, const std::optional<game::loaded_module>& overlay, const game::map_sheet& map, game::creature_route& route)
            : eboot(modules.eboot), sub(modules.sub), memory(overlay ? std::vector{&modules.task, &modules.sub, &*overlay} : std::vector{&modules.task, &modules.sub}), map(map), route(route),
              record(kind_record * static_cast<std::uint32_t>(route.kind)) {}

        void run() const {
            const auto sleeps = sleeping_actions.find(game::family_of(eboot, route.kind));
            const int need = memory.u8(needs + need_length * static_cast<std::uint32_t>(memory.u8(needs_of_kind + record)));
            if (sleeps == sleeping_actions.end() || need == 0) {
                return;
            }
            const game::monster_program program(memory, memory.u32(programs_of_kind + record + 4 * place_of_program()));
            const game::program_answers answers{.known = {{by_need, need}, {by_family, route.kind}, {by_neighbours, bytes::u8(route.record, neighbour_choice)}, {by_quest, bytes::u8(route.record, quest_choice)}},
                                                .sleeps = sleeps->second,
                                                .family_of = [this](const int kind) { return game::family_of(eboot, kind); },
                                                .room_of = [this](const int room) { return room_of(room); }};
            const std::optional<neighbour_map> ways = program.uses(go_towards_room) ? neighbours() : std::nullopt;
            for (const game::sleep_order& one : game::sleep_orders(program, answers)) {
                if (!one.room) {
                    route.sleeps = true;
                    continue;
                }
                const auto area = std::ranges::find(map.areas, *one.room, &game::map_area::room);
                if (area != map.areas.end() && (!ways || is_way(*ways, room_of(route.room), *one.room))) {
                    const auto [x, z] = bed_in(*one.room, one.bed);
                    route.sleeps = true;
                    route.nest = {.area = static_cast<int>(area - map.areas.begin()), .x = x, .z = z};
                    return;
                }
            }
        }

    private:
        [[nodiscard]] std::uint32_t place_of_program() const {
            const auto found = std::ranges::find_if(maps_of_programs, [this](const std::vector<int>& maps) { return std::ranges::contains(maps, route.map); });
            if (found == maps_of_programs.end()) {
                throw std::runtime_error(std::format("The monsters have no program for the map {}", route.map));
            }
            return static_cast<std::uint32_t>(found - maps_of_programs.begin());
        }

        [[nodiscard]] int room_by(const int room, const bool night) const {
            const std::uint32_t place = 2 * static_cast<std::uint32_t>(room);
            if (room == nothing || (sub.u16(is_night + place) != 0) == night) {
                return room;
            }
            const int other = sub.u16(other_rooms + place);
            return other == nothing ? room : other;
        }

        [[nodiscard]] int room_of(const int room) const {
            return room_by(room, sub.u16(nights + 2 * static_cast<std::uint32_t>(route.map)) != nothing);
        }

        // nothing when it knows none on this map
        [[nodiscard]] std::optional<neighbour_map> neighbours() const {
            const std::uint32_t by_map = memory.u32(neighbours_of_kind + record);
            if (by_map == 0) {
                return std::nullopt;
            }
            std::uint32_t choice = memory.u32(by_map + 4 * static_cast<std::uint32_t>(route.map));
            if (choice == 0) {
                return std::nullopt;
            }
            while (memory.u32(choice) != any_choice && memory.u32(choice) != bytes::u8(route.record, neighbour_choice)) {
                choice += 8;
            }
            neighbour_map out;
            const std::uint32_t rows = memory.u32(choice + 4);
            for (std::uint32_t row = 0; row < most_rows && !out.contains(nothing); row++) {
                const std::uint32_t list = memory.u32(rows + 8 * row + 4);
                std::vector<int>& near = out[room_of(memory.u16(rows + 8 * row))];
                near.clear();
                for (std::uint32_t number = 0; list != 0 && number < most_neighbours && memory.u16(list + 2 * number) != nothing; number++) {
                    near.push_back(room_of(memory.u16(list + 2 * number)));
                }
            }
            return out;
        }

        [[nodiscard]] static bool is_way(const neighbour_map& ways, const int from, const int to) {
            std::set<int> known{from};
            std::vector<int> open{from};
            while (!open.empty()) {
                const int room = open.back();
                open.pop_back();
                const auto own = ways.find(room);
                for (const int next : own != ways.end() ? own->second : ways.at(nothing)) {
                    if (known.insert(next).second) {
                        open.push_back(next);
                    }
                }
            }
            return known.contains(to);
        }

        [[nodiscard]] std::pair<double, double> bed_in(const int room, const std::optional<game::program_point>& bed) const {
            if (bed) {
                std::uint32_t row = memory.u32(memory.u32(places_of_kind + record) + 4 * static_cast<std::uint32_t>(bed->list));
                for (std::uint32_t number = 0; number < most_rows; number++, row += 8) {
                    if (const int of_row = memory.u16(row); of_row == nothing || room_by(of_row, false) == room_by(room, false)) {
                        const std::uint32_t place = memory.u32(row + 4) + 12 * static_cast<std::uint32_t>(bed->number);
                        return {memory.f32(place), memory.f32(place + 8)};
                    }
                }
            }
            // it lies down where it came in
            const std::uint32_t box = rooms + room_length * static_cast<std::uint32_t>(room) + size_of_room;
            return {sub.f32(box) / 2, sub.f32(box + 4) / 2};
        }

        const game::loaded_module& eboot;
        const game::loaded_module& sub;
        program_memory memory;
        const game::map_sheet& map;
        game::creature_route& route;
        std::uint32_t record;
    };
}

void game::read_nests(const code_modules& modules, const std::vector<map_sheet>& maps, const subfile_reader& files, std::vector<creature_route>& routes) {
    std::map<int, std::optional<loaded_module>> overlays;
    for (creature_route& route : routes) {
        const auto map = std::ranges::find(maps, route.map, &map_sheet::number);
        if (map == maps.end()) {
            throw std::runtime_error(std::format("Monster {} sleeps on the unknown map {}", route.kind, route.map));
        }
        auto overlay = overlays.find(route.kind);
        if (overlay == overlays.end()) {
            overlay = overlays.emplace(route.kind, read_monster_overlay(files, route.kind)).first;
        }
        nest_search(modules, overlay->second, *map, route).run();
    }
}
