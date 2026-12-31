#include "progress_reader.h"

#include <format>
#include <map>
#include <stdexcept>

namespace {
    constexpr std::uint32_t quest_done_function = 0x0884FDC4; // (save, quest)
    // 0x09C14300 loads the goal of a stage here, the next one stands a stage further
    constexpr std::uint32_t second_stage = 0x09C143B8;
    constexpr std::uint32_t stage_length = 0x28;
    constexpr int least_stage = 2;
    constexpr int most_stage = 14;
    // this goal asks for the key quests of G3 too
    constexpr int with_keys = 0x7D;
    constexpr int keys_stars = 11;

    // lists of the guild by stars less one
    constexpr std::uint32_t key_quests = 0x089AEFAC;
    constexpr std::uint32_t all_quests = 0x089AEF54;
    constexpr std::uint32_t most_quests = 64;

    // where 0x09C14800 loads the quest of a goal
    const std::map<int, std::uint32_t>& goal_quests() {
        static const std::map<int, std::uint32_t> out{{0x0A, 0x09C14DF0}, {0x0C, 0x09C14E1C}, {0x0E, 0x09C14E48}, {0x10, 0x09C14E74}, {0x12, 0x09C14EA0}, {0x14, 0x09C14EFC}, {0x16, 0x09C14F50},
                                                      {0x22, 0x09C1508C}, {0x24, 0x09C150B8}, {0x26, 0x09C150E4}, {0x28, 0x09C15110}, {0x2A, 0x09C1513C}, {0x2B, 0x09C15154}, {0x65, 0x09C14F68},
                                                      {0x67, 0x09C14F94}, {0x69, 0x09C14FC0}, {0x6B, 0x09C14FEC}, {0x78, 0x09C1516C}, {0x7A, 0x09C15198}, {0x7C, 0x09C151C4}, {0x7D, 0x09C151DC},
                                                      {0x7E, 0x09C15218}};
        return out;
    }
}

int game::constant_at(const loaded_module& module, const std::uint32_t address) {
    const std::uint32_t word = module.u32(address);
    const std::uint32_t operation = word >> 26;
    if ((operation != 9 && operation != 13) || (word >> 21 & 31) != 0) { // addiu, ori
        throw std::runtime_error(std::format("{:#x} holds {:#010x}, which loads no number", address, word));
    }
    return static_cast<int>(word & 0xFFFF);
}

void game::progress_reader::add_list(const std::uint32_t table, const int stars, unlock& out) const {
    const std::uint32_t list = eboot.u32(table + 4 * static_cast<std::uint32_t>(stars - 1));
    for (std::uint32_t place = 0; eboot.u16(list + 2 * place) != 0; place++) {
        if (place == most_quests) {
            throw std::runtime_error(std::format("The quests of the guild with {} stars have no end", stars));
        }
        out.quests.push_back(eboot.u16(list + 2 * place));
    }
}

game::unlock game::progress_reader::after_goal(const int goal) const {
    const auto found = goal_quests().find(goal);
    if (found == goal_quests().end()) {
        throw std::invalid_argument(std::format("The goal {:#x} is not a finished quest", goal));
    }
    if (sub.u32(found->second - 4) != (3U << 26 | (quest_done_function & 0x0FFFFFFF) >> 2)) { // jal
        throw std::runtime_error(std::format("The goal {:#x} does not ask for a finished quest", goal));
    }
    unlock out{false, {constant_at(sub, found->second)}};
    if (goal == with_keys) {
        add_list(key_quests, keys_stars, out);
    }
    return out;
}

game::unlock game::progress_reader::after_stage(const int stage) const {
    if (stage < least_stage || stage > most_stage) {
        throw std::invalid_argument(std::format("The stage {} is not a finished quest", stage));
    }
    return after_goal(constant_at(sub, second_stage + stage_length * static_cast<std::uint32_t>(stage - least_stage)));
}

game::unlock game::progress_reader::after_all_of_guild(const int least_stars, const int most_stars) const {
    unlock out;
    for (int stars = least_stars; stars <= most_stars; stars++) {
        add_list(all_quests, stars, out);
    }
    return out;
}
