#include "quest_content.h"

#include <array>
#include <cstdint>
#include <format>
#include <stdexcept>

#include "../util/bytes.h"

namespace {
    // the subfiles of the quests: a table for every sort of quest, in it one for every hundred
    constexpr std::uint32_t subfile_tables = 0x089A4D88;

    // the lock: four streams of numbers, x = x * factor mod prime, start with the first eight bytes
    constexpr std::size_t streams = 4;
    constexpr std::uint32_t factors = 0x089B0088;
    constexpr std::uint32_t primes = 0x089B0098;
    constexpr std::size_t locked_from = 8;
    constexpr std::size_t length_at = 8;
    constexpr std::size_t content_from = 0x20;

    // fields of the open file
    constexpr std::size_t header_pointer = 0x0;
    constexpr std::size_t groups_pointer = 0x14;
    constexpr std::size_t small_pointer = 0x18; // to a list of such lists
    constexpr std::size_t rank_at = 0x44;
    constexpr std::size_t stage_at = 0x49;
    constexpr std::size_t row_at = 0x4B;

    // fields of the header, which is the record the list of quests has too
    constexpr std::uint32_t hard_quest = 0x20000000;
    constexpr std::size_t frames_at = 0x10;
    constexpr std::size_t id_at = 0x18;
    constexpr std::size_t map_at = 0x1C;

    // a group of monsters and one of them
    constexpr std::size_t group_length = 16;
    constexpr std::size_t monsters_pointer = 12;
    constexpr std::size_t monster_length = 60;
    constexpr std::size_t monster_row_at = 5;
    constexpr std::size_t monster_area_at = 8;
    constexpr int row_of_quest = 0xFF;
    constexpr int end_of_monsters = 0xFFFF;

    std::string opened(const game::loaded_module& eboot, const std::string& locked) {
        std::array<std::uint32_t, streams> state{};
        std::array<std::uint32_t, streams> factor{};
        std::array<std::uint32_t, streams> prime{};
        for (std::size_t stream = 0; stream < streams; stream++) {
            const auto place = static_cast<std::uint32_t>(4 * stream);
            factor.at(stream) = eboot.u32(factors + place) & 0xFFFF;
            prime.at(stream) = eboot.u32(primes + place) & 0xFFFF;
            state.at(stream) = bytes::u16(locked, 2 * stream);
        }
        std::string out;
        for (std::size_t at = locked_from; at + 2 <= locked.size(); at += 2) {
            const std::size_t stream = at / 2 % streams;
            state.at(stream) = state.at(stream) * factor.at(stream) % prime.at(stream);
            const std::uint32_t open = static_cast<std::uint32_t>(bytes::u16(locked, at)) ^ state.at(stream);
            out += static_cast<char>(open & 0xFF);
            out += static_cast<char>(open >> 8);
        }
        const std::size_t length = bytes::u32(out, length_at - locked_from);
        return bytes::fits(out, content_from - locked_from, length) ? out.substr(content_from - locked_from, length) : "";
    }

    int rank_of(const int number) {
        switch (number) {
            case 1: return 1;
            case 2: return 2;
            case 5: return 3;
            default: return game::no_rank;
        }
    }

    void add_monsters(const std::string& file, std::size_t at, std::vector<game::placed_monster>& out) {
        const int row = bytes::u8(file, row_at);
        for (; bytes::u16(file, at) != end_of_monsters; at += monster_length) {
            if (!bytes::fits(file, at, monster_length)) {
                throw std::runtime_error("a monster is cut off");
            }
            const int own_row = bytes::u8(file, at + monster_row_at);
            out.push_back({bytes::u16(file, at), own_row == row_of_quest ? row : own_row, bytes::u16(file, at + monster_area_at), file.substr(at, monster_length)});
        }
    }

    game::quest_content read_open(const std::string& file, const int id) {
        const std::size_t header = bytes::u32(file, header_pointer);
        if (bytes::u16(file, header + id_at) != id) {
            throw std::runtime_error("the file is of another one");
        }
        return {id, rank_of(bytes::u8(file, rank_at)), bytes::u8(file, stage_at), (bytes::u32(file, header) & hard_quest) != 0, bytes::u8(file, header + map_at), static_cast<int>(bytes::u32(file, header + frames_at)), game::large_monsters_in(file)};
    }

    // the sorts of quests by their numbers: five of the village, two and three of the guild and the ones after them
    int table_of(const int id) {
        if (id < 10000) {
            return id / 1000;
        }
        if (id < 20000) {
            return (id - 10000) / 1000 + 5;
        }
        if (id < 30000) {
            return (id - 20000) / 1000 + 7;
        }
        return id < 40000 ? 10 : id < 50000 ? 11 : 12;
    }
}

std::vector<game::placed_monster> game::large_monsters_in(const std::string& open) {
    std::vector<placed_monster> out;
    for (std::size_t group = bytes::u32(open, groups_pointer); bytes::u32(open, group) != 0; group += group_length) {
        add_monsters(open, bytes::u32(open, group + monsters_pointer), out);
    }
    return out;
}

std::vector<game::placed_monster> game::small_monsters_in(const std::string& open) {
    std::vector<placed_monster> out;
    const std::size_t lists = bytes::u32(open, small_pointer);
    for (std::size_t at = lists; lists != 0 && bytes::u32(open, at) != 0; at += 4) {
        for (std::size_t group = bytes::u32(open, at); bytes::u32(open, group + monsters_pointer) != 0; group += group_length) {
            const std::size_t before = out.size();
            add_monsters(open, bytes::u32(open, group + monsters_pointer), out);
            // only their group knows the room
            for (std::size_t number = before; number < out.size(); number++) {
                out.at(number).area = static_cast<int>(bytes::u32(open, group));
            }
        }
    }
    return out;
}

int game::stage_in(const std::string& open) {
    return bytes::u8(open, stage_at);
}

std::size_t game::quest_subfile_of(const loaded_module& eboot, const int id) {
    if (id < 0 || id >= 60000) {
        throw std::runtime_error(std::format("Quest {} has no file", id));
    }
    const std::uint32_t hundreds = eboot.u32(subfile_tables + 4 * static_cast<std::uint32_t>(table_of(id)));
    const std::uint32_t files = eboot.u32(hundreds + 4 * static_cast<std::uint32_t>(id % 1000 / 100));
    const int number = eboot.s16(files + 2 * static_cast<std::uint32_t>(id % 100));
    if (number <= 0) {
        throw std::runtime_error(std::format("Quest {} has no file", id));
    }
    // the game counts the index entry that DATA.BIN starts with
    return static_cast<std::size_t>(number - 1);
}

std::string game::open_quest(const loaded_module& eboot, const int id, const std::string& locked) {
    try {
        return opened(eboot, locked);
    }
    catch (const std::exception& error) {
        throw std::runtime_error(std::format("Quest {}: {}", id, error.what()));
    }
}

game::quest_content game::read_quest(const loaded_module& eboot, const int id, const std::string& locked) {
    try {
        return read_open(opened(eboot, locked), id);
    }
    catch (const std::exception& error) {
        throw std::runtime_error(std::format("Quest {}: {}", id, error.what()));
    }
}
