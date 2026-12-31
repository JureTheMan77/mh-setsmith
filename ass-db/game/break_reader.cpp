#include "break_reader.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <utility>

namespace {
    using game::attack_kind;

    // the kinds that fight alike, their first one at the start of a list
    constexpr std::uint32_t families = 0x08998FF0;

    // Kind, part, how often its health has to run out, a scar, a bone and the number of the break, -1 when only the look changes. The game goes through it in 0x09ACFC08.
    constexpr std::uint32_t break_rows = 0x09BC9B50;
    constexpr std::uint32_t break_row = 32;
    constexpr std::uint32_t break_row_count = 62;

    // The ninth health of a kind takes the damage of the part here, only from hits that have everything of the next byte. See 0x09AC3620.
    constexpr std::uint32_t ninth_part = 0x09BB3D6A;
    constexpr std::uint32_t health_table = 0x09BB3DD4;
    constexpr std::uint32_t kind_record = 0x1D0;
    constexpr int healths = 8;
    constexpr int with_ninth = 9;
    constexpr int no_part = 0xFF;

    // which part takes the damage, the ninth health for the one of ninth_part
    constexpr int ninth = -1;

    struct rule {
        int number;
        std::vector<int> counted;
        int times;
        std::vector<attack_kind> needs{};
        std::optional<int> below{};
        bool all_of_them = false;
        bool falls_off = false;
    };

    // The breaks that the code of a kind sets on its own, by the first of its family.
    const std::vector<rule>& own_rules(const int family) {
        using enum attack_kind;
        static const std::vector<rule> head{{1, {6}, 2}};
        static const std::map<int, std::vector<rule>> all{
            {6, head}, {20, head}, // 0x09D15F5C and 0x09D1609C of em20
            {15, head}, // 0x09D15D34 of em15, also after part 0 once
            {40, {{1, {6}, 2}, {2, {6}, 3}, {3, {0}, 2}, {4, {1, 2}, 2}}}, // 0x09D159FC of em40
            {48, {{1, {ninth}, 2}, {2, {5, 6}, 2, {}, {}, true}}}, // 0x09B21868 and 0x09B1A3BC
            {51, {{1, {ninth}, 1}, {2, {4}, 1, {cut}}}}, // 0x09B2CADC and 0x09B3CA48
            {53, {{2, {ninth}, 1, {}, {}, false, true}}}, // 0x09B2CB30
            {54, {{0, {0}, 2, {}, 60}, {1, {5}, 2}}}, // 0x09D1C1E0 of em54
            {55, {{1, {3, 4, 5, 6}, 2, {}, {}, true}}}, // 0x09D19044 of em55
            {59, {{0, {0}, 1, {dragon}}}}, // 0x09D20238 of em59
            {64, {{0, {0}, 2, {dragon}, 60}, {1, {5}, 2}}},
            {65, {{0, {0}, 2, {dragon}, 60}, {1, {5}, 2}}},
            {67, {{1, {2}, 2}, {2, {2}, 2}, {3, {2}, 2}, {4, {5, 6}, 1}}}, // 0x09B1A3F0, the first three by the shell it wears
            {76, {{1, {0}, 4, {}, 50}, {2, {1}, 2, {impact}}}}, // this and the next two 0x09D3A3B8 of em75
            {81, {{3, {3}, 2}}},
            {88, {{1, {0}, 4, {}, 50}, {2, {2}, 2, {fire}}}},
        };
        static const std::vector<rule> none;
        const auto found = all.find(family);
        return found != all.end() ? found->second : none;
    }

    std::vector<attack_kind> kinds_of(const int mask) {
        using enum attack_kind;
        static const std::vector<std::pair<int, attack_kind>> bits = {{0x1, impact}, {0x2, cut}, {0x4, fire}, {0x10, water}, {0x20, dragon}, {0x40, thunder}, {0x80, ice}};
        std::vector<attack_kind> out;
        int left = mask;
        for (const auto& [bit, kind] : bits) {
            if ((mask & bit) != 0) {
                out.push_back(kind);
                left &= ~bit;
            }
        }
        if (left != 0) {
            throw std::runtime_error(std::format("Something breaks by {:#x}, which the game does not have", left));
        }
        return out;
    }

    // the part of the resistances with the most of its spheres
    int place_of(const std::vector<game::sphere_record>& spheres, const std::vector<int>& counted, const int kind) {
        std::map<int, int> places;
        for (const game::sphere_record& one : spheres) {
            if (std::ranges::contains(counted, one.counted)) {
                places[one.part]++;
            }
        }
        if (places.empty()) {
            throw std::runtime_error(std::format("Nothing hits what breaks on monster {}", kind));
        }
        return std::ranges::max_element(places, {}, &std::pair<const int, int>::second)->first;
    }
}

std::vector<game::creature_break> game::read_breaks(const loaded_module& eboot, const loaded_module& task, const std::vector<sphere_record>& spheres, const int kind) {
    const auto family_of = [&](const int one) { return eboot.u8(eboot.u32(families + 4 * static_cast<std::uint32_t>(one))); };
    const std::uint32_t record = kind_record * static_cast<std::uint32_t>(kind);
    const bool has_ninth = task.s16(task.u32(health_table + record) + 2 * with_ninth) == with_ninth && task.u8(ninth_part + record) != no_part;
    const int ninth_counted = has_ninth ? task.u8(ninth_part + record) : no_part;
    if (has_ninth && ninth_counted >= healths) {
        throw std::runtime_error(std::format("The ninth health of monster {} is of part {}", kind, ninth_counted));
    }

    // a part of the same break in two rows is one of two that do
    std::map<int, rule> rules;
    for (std::uint32_t row = break_rows; row < break_rows + break_row * break_row_count; row += break_row) {
        const int number = task.s16(row + 6);
        if (task.u8(row) == 0 || number < 0 || family_of(task.u8(row)) != family_of(kind)) {
            continue;
        }
        rule& one = rules.try_emplace(number, rule{number, {}, task.u8(row + 2)}).first->second;
        if (one.times != task.u8(row + 2)) {
            throw std::runtime_error(std::format("Break {} of monster {} comes at two times", number, kind));
        }
        one.counted.push_back(task.u8(row + 1));
    }
    for (const rule& one : own_rules(family_of(kind))) {
        if (!rules.emplace(one.number, one).second) {
            throw std::runtime_error(std::format("Break {} of monster {} is also in the table", one.number, kind));
        }
    }

    std::vector<creature_break> out;
    bool gives_ninth = false;
    for (auto& [number, one] : rules) {
        if (one.counted.front() == ninth) {
            if (!has_ninth) {
                throw std::runtime_error(std::format("Monster {} has no ninth health", kind));
            }
            gives_ninth = true;
            one.counted = {ninth_counted};
            one.needs = kinds_of(task.u8(ninth_part + 1 + record));
        }
        out.push_back({number, place_of(spheres, one.counted, kind), one.times, std::move(one.needs), one.below, one.all_of_them, one.falls_off});
    }
    if (has_ninth && !gives_ninth) {
        out.push_back({std::nullopt, place_of(spheres, {ninth_counted}, kind), 1, kinds_of(task.u8(ninth_part + 1 + record)), std::nullopt, false, true});
    }
    return out;
}
