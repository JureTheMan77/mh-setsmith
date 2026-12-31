#include "carve_reader.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <utility>

#include "broken_part.h"

namespace {
    using game::carve_place;
    using game::guide_rank;

    // a record for every kind: the lists of the body, the tail and what it drops for each of seven ranks, then how often the first two are carved
    constexpr std::uint32_t carve_records = 0x09CD3F20;
    constexpr std::uint32_t carve_record = 52;
    constexpr std::uint32_t carve_lists = 0x09CD2E20;
    constexpr std::uint32_t carve_ranks = 7;
    constexpr std::uint32_t times_at = 42;
    constexpr int no_list = 0xFFFF;

    // a row for every capture and break: the key, then the lists for six ranks
    constexpr std::uint32_t reward_rows = 0x09CD9630;
    constexpr std::uint32_t reward_row = 14;
    constexpr std::uint32_t reward_count = 153;
    constexpr std::uint32_t reward_lists = 0x09CD87C0;
    constexpr int capture_key = 0x80;

    constexpr int end_of_list = 0xFFFF;
    constexpr std::size_t longest_list = 20;

    // of the lists nobody gets
    constexpr std::array<const char*, 2> fillers = {"－－－－－－", "Dung"};

    // as in the files of the quests
    std::uint32_t column_of(const guide_rank rank) {
        switch (rank) {
            case guide_rank::first: return 0;
            case guide_rank::low: return 1;
            case guide_rank::high: return 2;
            case guide_rank::treasure: return 3;
            case guide_rank::training: return 4;
            case guide_rank::g: return 5;
        }
        throw std::logic_error("A rank without a column");
    }

    // chance, item and, when the entries have it, the amount; empty for a filler
    game::chance_list list_at(const game::loaded_module& sub, std::uint32_t at, const bool with_amount, const std::vector<std::string>& item_names, const std::string& what) {
        game::chance_list out;
        for (; sub.u16(at) != end_of_list; at += with_amount ? 6 : 4) {
            if (out.size() == longest_list) {
                throw std::runtime_error(what + " has no end");
            }
            out.push_back({sub.u16(at + 2), with_amount ? sub.u16(at + 4) : 1, sub.u16(at)});
        }
        if (out.size() == 1 && std::ranges::contains(fillers, item_names.at(static_cast<std::size_t>(out.front().item_index)))) {
            return {};
        }
        game::check_chances(out, static_cast<int>(item_names.size()), what);
        return out;
    }
}

std::vector<game::carve> game::read_carves(const loaded_module& sub, const lived_ranks& ranks, const std::vector<std::string>& item_names) {
    std::vector<carve> out;
    for (const auto& [kind, lived] : ranks) {
        const std::uint32_t record = carve_records + carve_record * static_cast<std::uint32_t>(kind - 1);
        for (const guide_rank rank : lived) {
            for (const carve_place place : {carve_place::body, carve_place::tail, carve_place::dropped}) {
                const auto group = static_cast<std::uint32_t>(std::to_underlying(place));
                const int number = sub.u16(record + 2 * (carve_ranks * group + column_of(rank)));
                if (number == no_list) {
                    continue;
                }
                chance_list list = list_at(sub, sub.u32(carve_lists + 4 * static_cast<std::uint32_t>(number)), false, item_names, std::format("Carve {} of monster {}", group, kind));
                if (list.empty()) {
                    continue;
                }
                const int times = place == carve_place::dropped ? 1 : sub.u8(record + times_at + group);
                if (times < 1 || times > 9) {
                    throw std::runtime_error(std::format("Monster {} is carved {} times", kind, times));
                }
                out.push_back({kind, rank, place, times, std::move(list)});
            }
        }
    }
    return out;
}

std::vector<game::creature_reward> game::read_creature_rewards(const loaded_module& sub, const lived_ranks& ranks, const std::vector<std::string>& item_names) {
    std::vector<creature_reward> out;
    for (std::uint32_t number = 0; number < reward_count; number++) {
        const std::uint32_t row = reward_rows + reward_row * number;
        const int kind = sub.u8(row);
        const int key = sub.u8(row + 1);
        const auto lived = ranks.find(kind);
        if (lived == ranks.end()) {
            continue;
        }
        for (const guide_rank rank : lived->second) {
            chance_list list = list_at(sub, sub.u32(reward_lists + 4 * static_cast<std::uint32_t>(sub.u16(row + 2 + 2 * column_of(rank)))), true, item_names, std::format("Reward {} of monster {}", key, kind));
            if (list.empty()) {
                continue;
            }
            if (key == capture_key) {
                out.push_back({kind, rank, std::nullopt, std::nullopt, std::move(list)});
            }
            else if (const std::optional<int> part = broken_part(kind, key)) {
                out.push_back({kind, rank, key, part, std::move(list)});
            }
        }
    }
    return out;
}
