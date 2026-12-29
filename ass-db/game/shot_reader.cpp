#include "shot_reader.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <functional>
#include <map>
#include <optional>
#include <stdexcept>
#include <utility>

namespace {
    // game_task
    constexpr std::uint32_t class_factor_table = 0x09BB2760; // two u8 by class
    constexpr std::array blade_classes = {0, 2, 3, 4, 6, 7, 8, 9};
    constexpr std::uint32_t shell_table = 0x09C06590; // two u8 by row
    constexpr int shell_rows = 15;
    constexpr std::uint32_t wyvern_fire_table = 0x09C065B0;
    constexpr int wyvern_fire_rows = 5;
    constexpr std::uint32_t shot_table = 0x09BF9600; // the first record is empty
    constexpr std::uint32_t shot_record = 24;
    constexpr std::uint32_t behaviour_table = 0x09BF9950;
    constexpr std::uint32_t behaviour_record = 36;
    constexpr std::uint32_t distance_pointers = 0x09BF9F60; // to s16, how far the ammo flies before its power changes
    constexpr std::uint32_t bomb_table = 0x09BF9FB8; // pairs of u16, the number of the bomb as a shot and how many
    constexpr std::uint32_t blast_table = 0x09BFD950;
    constexpr std::uint32_t blast_record = 24;
    constexpr std::uint32_t arrow_pointers = 0x09C011A8; // by shot kind to five u8, the numbers of the arrows
    constexpr std::uint32_t arrow_table = 0x09C00F90;
    constexpr std::uint32_t arrow_behaviour_table = 0x09C06FB0;
    constexpr std::uint32_t arrow_behaviour_record = 32;
    constexpr std::uint32_t arrow_range_pointers = 0x09C01238; // to five u8
    constexpr std::uint32_t arrow_angle_table = 0x09C011E8; // s16, 65536 is a full turn
    constexpr std::uint32_t arrow_side_table = 0x09C011FC; // s8, backwards by the place of the arrow
    constexpr std::uint32_t blast_shape_pointers = 0x09BFD8A8;
    constexpr std::uint32_t arrow_poison_table = 0x09C01310; // u8 by shot kind
    constexpr int shot_kinds = 15;
    constexpr int arrows_in_shot = 5;
    constexpr int no_arrow = 0x10;
    constexpr std::uint32_t range_count = 5;

    // EBOOT
    constexpr std::uint32_t item_table = 0x0899A238;
    constexpr std::uint32_t item_record = 24;
    constexpr int first_ammo_item = 96;
    constexpr std::uint32_t recoil_table = 0x08975BB0; // recoil and reload by ammo
    constexpr std::uint32_t clip_table = 0x08975BF4; // rows of 32 u8 by ammo
    constexpr std::uint32_t ranged_table = 0x0895E098;
    constexpr std::uint32_t ranged_record = 28;
    constexpr std::uint32_t rapid_mode_table = 0x0892E93C; // u32 bit of the ammo, f32 factor, u8 shots, u8 pace
    constexpr std::uint32_t rapid_mode_record = 12;
    constexpr int rapid_modes = 22;
    constexpr std::uint32_t rapid_weapon_table = 0x08976984; // s16 weapon, u32 bits of its modes
    constexpr std::uint32_t rapid_weapon_record = 8;
    constexpr int rapid_end = 999;
    constexpr int most_rapid_weapons = 200;

    constexpr int carry_any = 255;
    constexpr int ammo_kinds = 32;
    // 20 and 21 heal the monster, the ones from 28 on do not hurt it
    constexpr std::array hurting_ammo = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 22, 23, 24, 25, 26, 27};
    // Flaming, Water, Thunder and Freeze S, their element grows with the attack (0x09B6B670)
    // 0x088DA730 adds Normal, Pierce, Pellet, Crag and Clust S
    constexpr int last_from_skill = 14;
    constexpr int first_by_attack = 15;
    constexpr int last_by_attack = 18;

    std::optional<game::attribute_kind> kind_of(const int flags, const int number) {
        using enum game::attribute_kind;
        static const std::map<int, game::attribute_kind> bits = {{0x1, sleep}, {0x2, poison}, {0x4, paralysis}, {0x10, fire}, {0x20, water}, {0x40, thunder}, {0x80, ice}, {0x100, dragon}};
        if (flags == 0) {
            return std::nullopt;
        }
        const auto found = bits.find(flags);
        if (found == bits.end()) {
            throw std::runtime_error(std::format("Ammo {} has the attribute {:#x}, which the game does not have", number, flags));
        }
        return found->second;
    }

    void check_flight(const game::flight& one, const std::string& name) {
        const bool rising = std::ranges::adjacent_find(one.ranges, std::greater_equal{}) == one.ranges.end();
        if (one.most_hits < 1 || one.most_hits > 5 || !(one.speed >= 50 && one.speed <= 300) || !(one.speed_spread >= -50 && one.speed_spread <= 0) || one.ranges.empty() || one.ranges.back() < 1 || !rising || !(one.fall > 0 && one.fall < 5) || !(std::abs(one.fall_spread) < 1) || one.fall_after < 0 || one.fall_after > 60
            || !(one.lift >= 0 && one.lift < 0.1) || !(one.sway >= 0 && one.sway <= 10)) {
            throw std::runtime_error(std::format("{} does not fly as a shot of the game", name));
        }
    }

    // 0x09B6BF50 moves it, 0x09B699D8 counts the hits
    game::flight ammo_flight(const game::loaded_module& task, const int number) {
        using enum game::flight_kind;
        static const std::map<int, game::flight_kind> kinds = {{6, bounces}, {8, goes_through}, {9, bursts}};
        constexpr int dragon = 19;
        const std::uint32_t record = behaviour_table + behaviour_record * static_cast<std::uint32_t>(number);
        const auto kind = kinds.find(task.u8(record + 0x22));
        game::flight out{kind == kinds.end() ? ends : kind->second, kind == kinds.end() ? 1 : task.u8(record + 0x23), task.f32(record + 8), task.f32(record + 12), number == dragon ? 0.4 : 0.7, {}, task.f32(record + 0x10), task.f32(record + 0x14), task.s16(record + 0x20), task.f32(record + 0x18), task.f32(record + 0x1C)};
        // 0x09B6D610 counts how far it is, a list that ends early keeps the power the same
        const std::uint32_t ranges = task.u32(distance_pointers + 4 * static_cast<std::uint32_t>(task.u16(record + 4)));
        for (std::uint32_t range = 0; range < range_count && task.s16(ranges + 2 * range) >= 0; range++) {
            out.ranges.push_back(task.s16(ranges + 2 * range));
        }
        check_flight(out, std::format("Ammo {}", number));
        return out;
    }

    game::flight arrow_flight(const game::loaded_module& task, const int number) {
        constexpr int goes_through = 2;
        const std::uint32_t record = arrow_behaviour_table + arrow_behaviour_record * static_cast<std::uint32_t>(number);
        const bool through = task.u8(record + 30) == goes_through;
        game::flight out{through ? game::flight_kind::goes_through : game::flight_kind::ends, through ? task.u8(record + 31) : 1, task.f32(record + 4), task.f32(record + 8), 0.7, {},
                         task.f32(record + 0xC), -task.f32(record + 0x10), task.s16(record + 0x1C), task.f32(record + 0x14), task.f32(record + 0x18)};
        const std::uint32_t ranges = task.u32(arrow_range_pointers + 4 * static_cast<std::uint32_t>(task.u16(record + 2)));
        for (std::uint32_t range = 0; range < range_count; range++) {
            out.ranges.push_back(task.u8(ranges + range));
        }
        check_flight(out, std::format("Arrow {}", number));
        return out;
    }

    // 0x09B87710, only the arrows of Scatter have one
    double arrow_angle(const game::loaded_module& task, const int kind, const std::uint32_t place) {
        constexpr int first_scatter = 5;
        constexpr int last_scatter = 9;
        constexpr double turn = 65536;
        if (kind < first_scatter || kind > last_scatter) {
            return 0;
        }
        const int row = std::min(kind - first_scatter + 1, 4);
        const int side = static_cast<std::int8_t>(task.u8(arrow_side_table - place));
        return task.s16(arrow_angle_table + 2 * static_cast<std::uint32_t>(row)) * side * 360 / turn;
    }

    // of a shot or an explosion
    int fire_of(const game::loaded_module& task, const std::uint32_t hit) {
        constexpr int fire = 0x10;
        return task.u16(hit + 12) == fire ? task.u8(hit + 14) : 0;
    }

    // the explosion of Crag S, 0x09B7C968, and the bombs of Clust S: one that touches the monster hits as a shot, one on the ground explodes, 0x09B6D1D0
    void add_blast(const game::loaded_module& task, game::ammo& ammo) {
        constexpr int bombs = 7;
        constexpr int bomb_blast = 8;
        static const std::map<int, int> crag_blasts = {{3, 9}, {4, 15}, {5, 16}};
        const std::uint32_t record = behaviour_table + behaviour_record * static_cast<std::uint32_t>(ammo.id);
        const int behaviour = task.u8(record + 0x22);
        const auto crag = crag_blasts.find(behaviour);
        if (behaviour != bombs && crag == crag_blasts.end()) {
            return;
        }
        const std::uint32_t blast = blast_table + blast_record * static_cast<std::uint32_t>(behaviour == bombs ? bomb_blast : crag->second);
        ammo.blast_power = task.u8(blast + 2);
        ammo.blast_fire = fire_of(task, blast);
        ammo.blast_stun = task.u8(blast + 20);
        ammo.blast_radius = task.f32(task.u32(blast_shape_pointers + 4 * static_cast<std::uint32_t>(task.u8(blast + 10))) + 12);
        ammo.blasts = 1;
        if (behaviour == bombs) {
            const std::uint32_t pair = bomb_table + 4 * static_cast<std::uint32_t>(task.u8(record + 0x23));
            const std::uint32_t bomb = shot_table + shot_record * static_cast<std::uint32_t>(task.u16(pair) + 1);
            if (task.u8(bomb + 2) != ammo.blast_power) {
                throw std::runtime_error(std::format("A bomb of ammo {} hits with {} and explodes with {}", ammo.id, task.u8(bomb + 2), ammo.blast_power));
            }
            ammo.blast_fire = fire_of(task, bomb);
            ammo.blasts = task.u16(pair + 2);
        }
        if (ammo.blast_power == 0 || ammo.blasts < 1 || ammo.blasts > 10 || !(ammo.blast_radius >= 50 && ammo.blast_radius <= 1000)) {
            throw std::runtime_error(std::format("Ammo {} has an explosion the game does not have", ammo.id));
        }
    }

    std::uint32_t ranged_address(const int weapon) {
        return ranged_table + ranged_record * static_cast<std::uint32_t>(weapon);
    }

    std::vector<game::shell> shells_at(const game::loaded_module& task, const std::uint32_t table, const int rows) {
        std::vector<game::shell> out;
        for (int row = 0; row < rows; row++) {
            const std::uint32_t at = table + 2 * static_cast<std::uint32_t>(row);
            const game::shell one{row, task.u8(at), task.u8(at + 1)};
            if (one.power < 1 || one.power > 100 || one.fire < 1 || one.fire > 100) {
                throw std::runtime_error(std::format("The shell {} at {:#x} is none of the game", row, at));
            }
            out.push_back(one);
        }
        return out;
    }
}

std::vector<game::class_factor> game::read_class_factors(const loaded_module& task) {
    std::vector<class_factor> out;
    for (const int weapon_class : blade_classes) {
        const std::uint32_t at = class_factor_table + 2 * static_cast<std::uint32_t>(weapon_class);
        const class_factor one{weapon_class, task.u8(at), task.u8(at + 1)};
        if (std::max(one.cut, one.impact) < 50 || std::max(one.cut, one.impact) > 200) {
            throw std::runtime_error(std::format("Weapon class {} hits with {} and {} percent, which the game does not have", weapon_class, one.cut, one.impact));
        }
        out.push_back(one);
    }
    return out;
}

std::vector<game::shell> game::read_shells(const loaded_module& task) {
    return shells_at(task, shell_table, shell_rows);
}

std::vector<game::shell> game::read_wyvern_fires(const loaded_module& task) {
    return shells_at(task, wyvern_fire_table, wyvern_fire_rows);
}

int game::check_shell_row(const int row) {
    if (row < 0 || row >= shell_rows) {
        throw std::runtime_error(std::format("There is no shell {}", row));
    }
    return row;
}

std::vector<game::ammo> game::read_ammo(const loaded_module& eboot, const loaded_module& task, const std::vector<std::string>& item_names) {
    std::vector<ammo> out;
    for (const int number : hurting_ammo) {
        const int item = first_ammo_item + number;
        const std::uint32_t of_item = item_table + item_record * static_cast<std::uint32_t>(item);
        if (eboot.u16(of_item + 8) != number) {
            throw std::runtime_error(std::format("Item {} is not the ammo {}", item, number));
        }
        const std::uint32_t shot = shot_table + shot_record * static_cast<std::uint32_t>(number + 1);
        const std::uint32_t recoil = recoil_table + 2 * static_cast<std::uint32_t>(number);
        const int carried = eboot.u8(of_item + 3);
        const std::optional<attribute_kind> kind = kind_of(task.u16(shot + 12), number);
        ammo one{number, item_names.at(static_cast<std::size_t>(item)), task.u8(shot + 2), kind, kind ? task.u16(shot + 14) & 0xFF : 0, number >= first_by_attack && number <= last_by_attack,
                 ammo_flight(task, number), carried == carry_any ? std::nullopt : std::optional(carried), eboot.u8(recoil), eboot.u8(recoil + 1), 0, 0, 0, 0, 0};
        add_blast(task, one);
        if (one.power > 100 || one.recoil < 1 || one.recoil > 20 || one.reload < 1 || one.reload > 20 || carried < 1) {
            throw std::runtime_error(std::format("The ammo {} is none of the game", one.name));
        }
        out.push_back(std::move(one));
    }
    return out;
}

std::vector<game::arrow> game::read_arrows(const loaded_module& task) {
    std::vector<arrow> out;
    for (int kind = 0; kind < shot_kinds; kind++) {
        const std::uint32_t list = task.u32(arrow_pointers + 4 * static_cast<std::uint32_t>(kind));
        int position = 0;
        for (std::uint32_t slot = 0; slot < arrows_in_shot; slot++) {
            const int number = task.u8(list + slot);
            if (number == no_arrow) {
                continue;
            }
            const int power = task.u8(arrow_table + shot_record * static_cast<std::uint32_t>(number + 1) + 2);
            if (number > no_arrow || power < 1 || power > 50) {
                throw std::runtime_error(std::format("The shot {} has the arrow {}, which the game does not have", kind, number));
            }
            out.push_back({kind, position++, power, arrow_angle(task, kind, slot), arrow_flight(task, number)});
        }
    }
    return out;
}

std::vector<int> game::read_arrow_poison(const loaded_module& task) {
    std::vector<int> out;
    for (std::uint32_t kind = 0; kind < shot_kinds; kind++) {
        out.push_back(task.u8(arrow_poison_table + kind));
    }
    return out;
}

std::vector<game::loaded_ammo> game::read_loaded_ammo(const loaded_module& eboot, const int weapon) {
    const std::uint32_t record = ranged_address(weapon);
    const std::uint32_t row = clip_table + ammo_kinds * static_cast<std::uint32_t>(eboot.u8(record + 16));
    const std::uint32_t loads = eboot.u32(record + 24);
    std::vector<loaded_ammo> out;
    for (const int number : hurting_ammo) {
        const bool loadable = (loads >> number & 1) != 0;
        if (loadable || number <= last_from_skill) {
            out.push_back({number, eboot.u8(row + static_cast<std::uint32_t>(number)), !loadable});
        }
    }
    return out;
}

std::vector<game::rapid_fire> game::read_rapid_fire(const loaded_module& eboot, const int weapon) {
    std::vector<rapid_fire> out;
    for (std::uint32_t number = 0; number < most_rapid_weapons; number++) {
        const std::uint32_t record = rapid_weapon_table + rapid_weapon_record * number;
        const int found = eboot.s16(record);
        if (found == rapid_end) {
            return out;
        }
        if (found != weapon) {
            continue;
        }
        const std::uint32_t modes = eboot.u32(record + 4);
        for (std::uint32_t mode = 0; mode < rapid_modes; mode++) {
            if ((modes >> mode & 1) == 0) {
                continue;
            }
            const std::uint32_t at = rapid_mode_table + rapid_mode_record * mode;
            const std::uint32_t bit = eboot.u32(at);
            const auto ammo = std::ranges::find_if(hurting_ammo, [bit](const int one) { return bit == 1U << one; });
            // the game has a mode for Recov S too
            if (ammo == hurting_ammo.end()) {
                continue;
            }
            const rapid_fire one{*ammo, eboot.u8(at + 8), static_cast<double>(eboot.f32(at + 4)), eboot.u8(at + 9)};
            if (one.shots < 2 || one.shots > 5 || !(one.factor > 0 && one.factor <= 1) || one.pace > 3) {
                throw std::runtime_error(std::format("The rapid fire {} of weapon {} is none of the game", mode, weapon));
            }
            out.push_back(one);
        }
    }
    throw std::runtime_error("The table of rapid fire has no end");
}

std::vector<game::coating> game::read_coatings(const loaded_module& eboot, const int weapon) {
    using enum coating_kind;
    struct coating_bits {
        coating_kind kind;
        std::uint32_t usable;
        std::uint32_t improved;
    };
    constexpr std::array bits = {coating_bits{power, 0x2, 0}, coating_bits{poison, 0x4, 0x80}, coating_bits{paralysis, 0x8, 0x100},
                                 coating_bits{sleep, 0x10, 0x200}, coating_bits{close_range, 0x20, 0}, coating_bits{paint, 0x40, 0}};
    const std::uint32_t takes = eboot.u32(ranged_address(weapon) + 24);
    std::vector<coating> out;
    for (const coating_bits& one : bits) {
        if ((takes & one.usable) != 0) {
            out.push_back({one.kind, (takes & one.improved) != 0});
        }
    }
    return out;
}
