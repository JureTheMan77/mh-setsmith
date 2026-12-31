#include "quest_sheet.h"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <format>
#include <stdexcept>

#include "../util/bytes.h"
#include "quest_content.h"

namespace {
    // fields of the open file
    constexpr std::size_t header_pointer = 0x0;
    constexpr std::size_t box_pointer = 0x8;
    constexpr std::size_t rewards_pointer = 0xC;
    constexpr std::size_t rank_at = 0x44;

    // fields of the header
    constexpr std::size_t fee_at = 0x4;
    constexpr std::size_t reward_at = 0x8;
    constexpr std::size_t penalty_at = 0xC;
    constexpr std::size_t frames_at = 0x10;
    constexpr std::size_t texts_pointer = 0x14;
    constexpr std::size_t id_at = 0x18;
    constexpr std::size_t stars_at = 0x1A;
    constexpr std::size_t map_at = 0x1C;
    constexpr std::size_t requirement_at = 0x1D;

    // where a monster stands, in its record
    constexpr std::size_t x_at = 0x20;
    constexpr std::size_t z_at = 0x28;

    // the order of the texts
    enum text { name, goal, failure, description, monsters, client };

    constexpr int end_of_list = 0xFFFF;
    constexpr std::size_t box_length = 40; // more than any quest has

    // 0x0886F88C decides by this number of a group whether it is paid
    constexpr int main_group = 0x8000;
    constexpr int extra_group = 0x8001;
    constexpr int slain_group = 1;
    constexpr int first_minutes = 0x24;
    constexpr int last_minutes = 0x35;
    constexpr int hunted_from = 0xF7;
    constexpr int last_hunted = 0x101;
    constexpr int first_points = 0x10C;
    constexpr int last_points = 0x119;
    constexpr std::uint32_t minutes_table = 0x089A52CC;
    constexpr std::uint32_t points_table = 0x0896DE54;
    constexpr std::uint32_t points_of_quest = 56;

    // which quests the numbers belong to
    constexpr int first_treasure = 4001;
    constexpr int first_village = 10000;
    constexpr int first_nekoht = 11000;
    constexpr int first_training = 20000;
    constexpr int first_event = 60000;
    constexpr int first_challenge = 61000;

    game::quest_giver giver_of(const int id) {
        using enum game::quest_giver;
        if (id < first_treasure) {
            return guild;
        }
        if (id < first_village) {
            return treasure;
        }
        if (id < first_nekoht) {
            return village;
        }
        if (id < first_training) {
            return nekoht;
        }
        return id < first_event ? training : id < first_challenge ? event : challenge;
    }

    game::guide_rank rank_of(const int number, const game::quest_giver giver) {
        using enum game::guide_rank;
        // these lend the gear, whatever rank their files have
        if (giver == game::quest_giver::training || giver == game::quest_giver::challenge) {
            return training;
        }
        switch (number) {
            case 0: return first;
            case 1: return low;
            case 2: return high;
            case 3: return treasure;
            case 5: return g;
            default: throw std::runtime_error(std::format("the rank {} is unknown", number));
        }
    }

    game::quest_reward condition_of(const game::loaded_module& eboot, const int id, const int number) {
        using enum game::reward_kind;
        if (number == main_group) {
            return {main, 0, {}};
        }
        if (number == extra_group) {
            return {extra, 0, {}};
        }
        if (number == slain_group) {
            return {slain, 0, {}};
        }
        if (number >= first_minutes && number <= last_minutes) {
            return {minutes, static_cast<int>(eboot.u32(minutes_table + 4 * static_cast<std::uint32_t>(number - first_minutes))), {}};
        }
        if (number > hunted_from && number <= last_hunted) {
            return {hunted, number - hunted_from, {}};
        }
        if (number >= first_points && number <= last_points && giver_of(id) == game::quest_giver::treasure) {
            return {points, static_cast<int>(eboot.u32(points_table + points_of_quest * static_cast<std::uint32_t>(id) + 4 * static_cast<std::uint32_t>(number))), {}};
        }
        throw std::runtime_error(std::format("the condition {:#x} of a reward is unknown", number));
    }

    std::vector<game::quest_reward> rewards_in(const game::loaded_module& eboot, const std::string& file, const int id, const int item_count) {
        std::vector<game::quest_reward> out;
        for (std::size_t group = bytes::u32(file, rewards_pointer); bytes::u16(file, group) != end_of_list; group += 8) {
            game::quest_reward reward = condition_of(eboot, id, bytes::u16(file, group));
            for (std::size_t at = bytes::u32(file, group + 4); bytes::u16(file, at) != end_of_list; at += 6) {
                reward.list.push_back({bytes::u16(file, at + 2), bytes::u16(file, at + 4), bytes::u16(file, at)});
            }
            game::check_chances(reward.list, item_count, std::format("reward {}", out.size() + 1));
            out.push_back(std::move(reward));
        }
        return out;
    }

    std::vector<game::supply> supplies_in(const std::string& file, const int item_count) {
        std::vector<game::supply> out;
        for (std::size_t at = bytes::u32(file, box_pointer); bytes::u16(file, at) != 0; at += 4) {
            out.push_back({bytes::u16(file, at), bytes::u16(file, at + 2)});
            if (out.back().item_index >= item_count || out.size() > box_length) {
                throw std::runtime_error("the box holds what the game does not have");
            }
        }
        return out;
    }

    std::vector<game::quest_creature> creatures_in(const std::string& file) {
        std::vector<game::placed_monster> placed = game::large_monsters_in(file);
        placed.append_range(game::small_monsters_in(file));
        std::vector<game::quest_creature> out;
        for (const game::placed_monster& one : placed) {
            const auto coordinate = [&](const std::size_t at) { return static_cast<double>(std::bit_cast<float>(bytes::u32(one.record, at))); };
            out.push_back({.kind = one.kind, .row = one.row, .room = one.area, .x = coordinate(x_at), .z = coordinate(z_at)});
        }
        return out;
    }

    std::string text_of(const std::string& file, const std::size_t header, const text which) {
        const std::size_t table = bytes::u32(file, bytes::u32(file, header + texts_pointer));
        const std::size_t start = bytes::u32(file, table + 4 * static_cast<std::size_t>(which));
        const std::size_t end = start < file.size() ? file.find('\0', start) : std::string::npos;
        if (end == std::string::npos) {
            throw std::runtime_error("a text runs past the end");
        }
        return bytes::to_utf8(file.substr(start, end - start));
    }

    game::quest sheet_of(const game::loaded_module& eboot, const std::string& file, const int id, const game::quest_words& words) {
        const std::size_t header = bytes::u32(file, header_pointer);
        if (bytes::u16(file, header + id_at) != id) {
            throw std::runtime_error("the file is of another one");
        }
        const auto number = [&](const std::size_t at) { return static_cast<int>(bytes::u32(file, header + at)); };
        const std::size_t requirement = bytes::u8(file, header + requirement_at);
        const game::quest_giver giver = giver_of(id);
        return {
            .id = id,
            .name = text_of(file, header, name),
            .rank = rank_of(bytes::u8(file, rank_at), giver),
            .giver = giver,
            .stars = bytes::u8(file, header + stars_at),
            .map = bytes::u8(file, header + map_at),
            .goal = text_of(file, header, goal),
            .failure = text_of(file, header, failure),
            .description = text_of(file, header, description),
            .client = text_of(file, header, client),
            .fee = number(fee_at),
            .reward = number(reward_at),
            .penalty = number(penalty_at),
            .frames = number(frames_at),
            .requirement = requirement == 0 ? "" : words.requirements.at(requirement),
            .rewards = rewards_in(eboot, file, id, words.item_count),
            .supplies = supplies_in(file, words.item_count),
            .stage = game::stage_in(file),
            .creatures = creatures_in(file),
        };
    }
}

game::quest game::read_quest_sheet(const loaded_module& eboot, const std::string& open, const int id, const quest_words& words) {
    try {
        return sheet_of(eboot, open, id, words);
    }
    catch (const std::exception& error) {
        throw std::runtime_error(std::format("Quest {}: {}", id, error.what()));
    }
}
