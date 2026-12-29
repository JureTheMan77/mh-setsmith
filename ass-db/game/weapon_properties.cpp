#include "weapon_properties.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <utility>

#include "../util/bytes.h"

namespace {
    // a pointer of the EBOOT minus this is its place in the file
    constexpr std::uint32_t eboot_base = 0x08801A4C;
    constexpr size_t attack_factor_table = 0x1366B8; // u32 by class
    constexpr size_t sharpness_table = 0x174CEC; // a pointer by class to rows of seven s16
    constexpr size_t sharpness_row = 14;
    constexpr size_t two_attribute_table = 0x175208; // the dual blades with two attributes, up to weapon -1
    constexpr size_t two_attribute_record = 10;
    constexpr size_t most_two_attribute_records = 100;
    constexpr size_t bowgun_stage_table = 0x174EF8; // four pointers to a row by stage
    constexpr size_t bowgun_stage_row = 0x18;
    constexpr size_t shot_table = 0x1748E8; // rows of four u8

    size_t pointer_at(const std::string& binary, const size_t offset) {
        const std::uint32_t address = bytes::u32(binary, offset);
        if (address < eboot_base) {
            throw std::runtime_error(std::format("The pointer {:#x} at {:#x} points outside the game program", address, offset));
        }
        return address - eboot_base;
    }

    // the element or status of a weapon record: a kind from 1 on and its value, both 0 without one
    void add_attribute(game::weapon& weapon, const std::vector<game::attribute_kind>& kinds, const int kind, const int value) {
        if (kind == 0 && value == 0) {
            return;
        }
        if (kind < 1 || static_cast<size_t>(kind) > kinds.size() || value < 1) {
            throw std::runtime_error(std::format("Weapon {} has the attribute {} with the value {}, which the game does not have", weapon.name, kind, value));
        }
        weapon.attributes.push_back({kinds.at(kind - 1), value});
    }

    const std::vector<game::attribute_kind> elements = {game::attribute_kind::fire, game::attribute_kind::water, game::attribute_kind::thunder, game::attribute_kind::dragon,
                                                        game::attribute_kind::ice};
    const std::vector<game::attribute_kind> statuses = {game::attribute_kind::poison, game::attribute_kind::paralysis, game::attribute_kind::sleep};
}

int game::read_attack_factor(const std::string& binary, const int weapon_class) {
    const std::uint32_t factor = bytes::u32(binary, attack_factor_table + 4 * static_cast<size_t>(weapon_class));
    // the game has 120 to 520
    if (factor < 1 || factor > 1000) {
        throw std::runtime_error(std::format("Weapon class {} has the attack factor {}, which the game does not have", weapon_class, factor));
    }
    return static_cast<int>(factor);
}

game::two_attributes game::read_two_attributes(const std::string& binary) {
    using enum attribute_kind;
    const std::map<int, attribute_kind> bits = {{0x1, sleep}, {0x2, poison}, {0x4, paralysis}, {0x10, fire}, {0x20, water}, {0x40, thunder}, {0x80, ice}, {0x100, dragon}};
    two_attributes out;
    for (size_t number = 0; number < most_two_attribute_records; number++) {
        const size_t offset = two_attribute_table + number * two_attribute_record;
        const std::uint16_t weapon = bytes::u16(binary, offset);
        if (weapon == 0xFFFF) {
            return out;
        }
        std::vector<weapon_attribute> both;
        for (const size_t at : {offset + 2, offset + 6}) {
            const auto kind = bits.find(bytes::u16(binary, at));
            const int value = static_cast<std::int16_t>(bytes::u16(binary, at + 2));
            if (kind == bits.end() || value < 1) {
                throw std::runtime_error(std::format("Weapon {} of the table of two attributes has one the game does not have", weapon));
            }
            both.push_back({kind->second, value});
        }
        out.emplace(weapon, std::move(both));
    }
    throw std::runtime_error("The table of weapons with two attributes has no end");
}

void game::read_blade_properties(const std::string& binary, const size_t offset, const two_attributes& pairs, weapon& weapon) {
    weapon.defence = bytes::u8(binary, offset + 12);
    weapon.affinity = bytes::s8(binary, offset + 13);
    add_attribute(weapon, elements, bytes::u8(binary, offset + 14), bytes::u8(binary, offset + 15));
    add_attribute(weapon, statuses, bytes::u8(binary, offset + 16), bytes::u8(binary, offset + 17));
    if (const auto both = pairs.find(weapon.index); both != pairs.end()) {
        weapon.attributes.insert(weapon.attributes.end(), both->second.begin(), both->second.end());
    }
    if (weapon.attributes.size() > 2) {
        throw std::runtime_error(std::format("Weapon {} has {} attributes", weapon.name, weapon.attributes.size()));
    }
    weapon_sharpness sharpness{};
    sharpness.level = bytes::u8(binary, offset + 9);
    const size_t row = pointer_at(binary, sharpness_table + 4 * static_cast<size_t>(weapon.weapon_class)) + bytes::u8(binary, offset + 8) * sharpness_row;
    for (size_t colour = 0; colour < sharpness.bounds.size(); colour++) {
        sharpness.bounds.at(colour) = static_cast<std::int16_t>(bytes::u16(binary, row + 2 * colour));
    }
    if (sharpness.level > 6 || sharpness.bounds.front() < 0 || !std::ranges::is_sorted(sharpness.bounds)) {
        throw std::runtime_error(std::format("Weapon {} has a sharpness the game does not have", weapon.name));
    }
    weapon.sharpness = sharpness;
}

void game::read_ranged_properties(const std::string& binary, const size_t offset, weapon& weapon) {
    constexpr int bow = 10;
    weapon.defence = bytes::u8(binary, offset + 26);
    weapon.affinity = bytes::s8(binary, offset + 29);
    const int recoil_or_levels = bytes::u8(binary, offset + 27);
    if (weapon.weapon_class == bow) {
        add_attribute(weapon, elements, bytes::u8(binary, offset + 33), bytes::u8(binary, offset + 34));
        weapon.charge_levels = recoil_or_levels;
        if (weapon.charge_levels < 2 || weapon.charge_levels > 4) {
            throw std::runtime_error(std::format("Bow {} has {} charge levels", weapon.name, weapon.charge_levels));
        }
        // Capacity Up adds one level, four are the most
        const int reachable = std::min(weapon.charge_levels + 1, 4);
        for (int level = 0; level < reachable; level++) {
            const int kind = bytes::u8(binary, shot_table + 4 * static_cast<size_t>(bytes::u8(binary, offset + 32)) + level);
            if (kind > 14) {
                throw std::runtime_error(std::format("Bow {} has the shot {}, which the game does not have", weapon.name, kind));
            }
            weapon.shots.push_back(kind);
        }
        return;
    }
    bowgun_stats bowgun{};
    bowgun.reload = bytes::s8(binary, offset + 35) + 3;
    bowgun.recoil = recoil_or_levels;
    const int stages = bytes::u8(binary, offset + 19);
    if (bowgun.reload < 0 || bowgun.reload > 9 || bowgun.recoil > 6 || stages > 3) {
        throw std::runtime_error(std::format("Bowgun {} has a reload, recoil or stage table the game does not have", weapon.name));
    }
    const size_t row = pointer_at(binary, bowgun_stage_table + 4 * static_cast<size_t>(stages));
    for (size_t stage = 0; stage < bowgun.stage_attack.size(); stage++) {
        bowgun.stage_attack.at(stage) = static_cast<std::int16_t>(bytes::u16(binary, row + stage * bowgun_stage_row));
    }
    const size_t last = row + (bowgun.stage_attack.size() - 1) * bowgun_stage_row;
    bowgun.shot_speed = std::bit_cast<float>(bytes::u32(binary, last + 4));
    bowgun.shot_reach = std::bit_cast<float>(bytes::u32(binary, last + 0x14));
    bowgun.shot_spread = std::bit_cast<float>(bytes::u32(binary, last + 8));
    bowgun.shot_fall = std::bit_cast<float>(bytes::u32(binary, last + 0xC));
    bowgun.shot_sway = std::bit_cast<float>(bytes::u32(binary, last + 0x10));
    if (!(bowgun.shot_speed > 0.5 && bowgun.shot_speed < 1.5 && bowgun.shot_reach > 0.5 && bowgun.shot_reach < 2 && bowgun.shot_spread >= 0 && bowgun.shot_spread < 5 && bowgun.shot_fall >= 0 && bowgun.shot_fall < 5 && bowgun.shot_sway >= 0 && bowgun.shot_sway < 10)) {
        throw std::runtime_error(std::format("Bowgun {} shoots with a speed the game does not have", weapon.name));
    }
    weapon.bowgun = bowgun;
}

void game::check_two_attributes(const two_attributes& pairs, const std::vector<weapon>& weapons) {
    constexpr int dual_blades = 6;
    for (const auto& [index, both] : pairs) {
        if (std::ranges::none_of(weapons, [index](const weapon& one) { return one.index == index && one.weapon_class == dual_blades; })) {
            throw std::runtime_error(std::format("Weapon {} of the table of two attributes is no pair of dual blades", index));
        }
    }
}
