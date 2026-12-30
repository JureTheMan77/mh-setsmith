#include "monster_state_reader.h"

#include <array>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <utility>

namespace {
    constexpr std::uint32_t kind_record = 0x1D0;
    constexpr std::uint32_t health_table = 0x09BB3D20;
    constexpr std::uint32_t rage_table = 0x09BB3DCC; // of pointers
    constexpr std::array<std::pair<game::status, std::uint32_t>, 3> status_tables = {{{game::status::paralysis, 0x09BB3D30}, {game::status::stun, 0x09BB3D3A}, {game::status::sleep, 0x09BB3D44}}};
    constexpr int never = -1;

    std::uint32_t record_of(const std::uint32_t table, const int kind) {
        return table + kind_record * static_cast<std::uint32_t>(kind);
    }
}

std::vector<game::monster_status> game::statuses_of(const loaded_module& task, const int kind) {
    std::vector<monster_status> out;
    for (const auto& [status, table] : status_tables) {
        const std::uint32_t record = record_of(table, kind);
        // the fourth field, the length, is not how long the monster lies
        const monster_status one = {status, task.s16(record), task.s16(record + 2), task.s16(record + 4), task.s16(record + 8)};
        if (one.threshold == never) {
            continue;
        }
        if (one.threshold < 1 || one.drain_frames < 1 || one.drain < 1 || one.growth < 0) {
            throw std::runtime_error(std::format("Monster {} has a status with values the game does not have", kind));
        }
        out.push_back(one);
    }
    return out;
}

std::optional<game::monster_rage> game::rage_of(const loaded_module& task, const int kind) {
    const std::uint32_t record = task.u32(record_of(rage_table, kind));
    if (record == 0) {
        return std::nullopt;
    }
    monster_rage out = {task.s16(record), task.s16(record + 2), static_cast<double>(task.f32(record + 12)), {}, static_cast<double>(task.f32(record + 8))};
    for (std::uint32_t number = 0; number < out.factors.size(); number++) {
        out.factors.at(number) = static_cast<double>(task.f32(record + 16 + 4 * number));
        if (!(out.factors.at(number) >= 0 && out.factors.at(number) <= 100)) {
            throw std::runtime_error(std::format("Monster {} gets angry in a way the game does not have", kind));
        }
    }
    if (out.threshold < 1 || out.length < 1 || !(out.defence > 0 && out.defence <= 2) || !(out.attack > 0 && out.attack <= 5)) {
        throw std::runtime_error(std::format("Monster {} has a rage the game does not have", kind));
    }
    return out;
}

int game::health_of(const loaded_module& task, const int kind) {
    const int out = task.s16(record_of(health_table, kind));
    if (out < 1) {
        throw std::runtime_error(std::format("Monster {} has the health {}", kind, out));
    }
    return out;
}
