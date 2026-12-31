#include "carve_reader.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <utility>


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
    constexpr int most_times = 9;

    // What the table does not name, the monsters choose it in their own overlays and the dung in game_task. A body that is carved at three places has them together.
    struct own_carve {
        int kind;
        carve_place place;
        int number;
        int times;
        std::array<int, 6> lists; // by column_of
    };

    constexpr std::array own_carves = {
        own_carve{2, carve_place::body, 0, 3 * 3, {1007, 1072, 1007, 1007, 1033, 1055}},
        own_carve{36, carve_place::body, 0, 3 * 3, {1008, 1073, 1008, 1008, 1036, 1056}},
        own_carve{71, carve_place::body, 0, 3 * 3, {1047, 1074, 1009, 1009, 1041, 1057}},
        own_carve{7, carve_place::body, 0, 3 * 3, {1001, 1001, 1003, 1001, 1034, 1051}},
        own_carve{7, carve_place::back, 0, 3, {1002, 1002, 1004, 1002, 1035, 1052}},
        own_carve{50, carve_place::body, 0, 3 * 3, {1005, 1005, 1005, 1005, 1037, 1053}},
        own_carve{50, carve_place::back, 0, 3, {1006, 1006, 1006, 1006, 1038, 1054}},
        own_carve{55, carve_place::body, 0, 5, {1030, 1030, 1010, 1030, 1039, 1058}},
        own_carve{55, carve_place::back, 0, 3, {1031, 1031, 1011, 1031, 1040, 1059}},
        own_carve{58, carve_place::body, 0, 5, {1068, 1068, 1068, 1068, 1070, 1068}},
        own_carve{58, carve_place::back, 0, 99, {1069, 1069, 1069, 1069, 1071, 1069}},
        own_carve{58, carve_place::dropped, 0, 1, {1076, 1076, 1076, 1076, 1076, 1075}},
        own_carve{20, carve_place::feigned, 0, 3, {1028, 1028, 1028, 1028, 1042, 1066}},
        own_carve{39, carve_place::feigned, 0, 3, {1048, 1048, 1048, 1048, 1050, 1067}},
        own_carve{52, carve_place::dropped, 1, 1, {1013, 1016, 1019, 1022, 1025, 1060}},
        own_carve{52, carve_place::dropped, 2, 1, {1014, 1017, 1020, 1023, 1026, 1061}},
        own_carve{52, carve_place::dropped, 3, 1, {1015, 1018, 1021, 1024, 1027, 1062}},
        own_carve{85, carve_place::dropped, 1, 1, {1080, 1080, 1080, 1080, 1085, 1063}},
        own_carve{85, carve_place::dropped, 2, 1, {1081, 1081, 1081, 1081, 1086, 1064}},
        own_carve{85, carve_place::dropped, 3, 1, {1082, 1082, 1082, 1082, 1087, 1065}},
    };

    // a row for every capture and break: the key, then the lists for six ranks
    constexpr std::uint32_t reward_rows = 0x09CD9630;
    constexpr std::uint32_t reward_row = 14;
    constexpr std::uint32_t reward_count = 153;
    constexpr std::uint32_t reward_lists = 0x09CD87C0;
    constexpr int capture_key = 0x80;
    constexpr int kirin = 33;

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

    game::chance_list carve_list(const game::loaded_module& sub, const int number, const std::vector<std::string>& item_names, const std::string& what) {
        return list_at(sub, sub.u32(carve_lists + 4 * static_cast<std::uint32_t>(number)), false, item_names, what);
    }
}

std::vector<game::carve> game::read_carves(const loaded_module& sub, const lived_ranks& ranks, const std::vector<std::string>& item_names) {
    std::vector<carve> out;
    for (const auto& [kind, lived] : ranks) {
        const std::uint32_t record = carve_records + carve_record * static_cast<std::uint32_t>(kind - 1);
        for (const guide_rank rank : lived) {
            for (const auto& [place, group] : {std::pair(carve_place::body, 0U), std::pair(carve_place::tail, 1U), std::pair(carve_place::dropped, 2U)}) {
                const int number = sub.u16(record + 2 * (carve_ranks * group + column_of(rank)));
                if (number == no_list) {
                    continue;
                }
                chance_list list = carve_list(sub, number, item_names, std::format("Carve {} of monster {}", group, kind));
                if (list.empty()) {
                    continue;
                }
                const int times = place == carve_place::dropped ? 1 : sub.u8(record + times_at + group);
                if (times < 1 || times > most_times) {
                    throw std::runtime_error(std::format("Monster {} is carved {} times", kind, times));
                }
                out.push_back({kind, rank, place, times, std::move(list)});
            }
            for (const own_carve& own : own_carves) {
                if (own.kind != kind) {
                    continue;
                }
                if (chance_list list = carve_list(sub, own.lists.at(column_of(rank)), item_names, std::format("Carve of monster {} by its own", kind)); !list.empty()) {
                    out.push_back({kind, rank, own.place, own.times, std::move(list), own.number});
                }
            }
        }
    }
    return out;
}

std::vector<game::creature_reward> game::read_creature_rewards(const loaded_module& sub, const lived_ranks& ranks, const std::vector<creature>& creatures, const std::vector<std::string>& item_names) {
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
            else if (kind != kirin) { // it has a reward for a break that never comes
                const std::vector<creature_break>& breaks = std::ranges::find(creatures, kind, &creature::kind)->breaks;
                const auto broken = std::ranges::find(breaks, key, &creature_break::number);
                if (broken == breaks.end()) {
                    throw std::runtime_error(std::format("Break {} of monster {} is not one the game has", key, kind));
                }
                out.push_back({kind, rank, key, broken->part, std::move(list)});
            }
        }
    }
    return out;
}
