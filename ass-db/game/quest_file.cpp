#include "game_data.h"

#include <algorithm>
#include <array>
#include <format>
#include <stdexcept>

#include "../util/bytes.h"

namespace {
    // a quest record holds its id and its name at these offsets
    constexpr size_t id_at = 0x18;
    constexpr size_t name_at = 0x34;
    constexpr size_t map_at = 0x1C;
    // two aims: what to do, the kind of the monster and how many
    constexpr std::array<size_t, 2> aims_at = {0x20, 0x28};
    constexpr int hunt = 1;
    constexpr int capture = 4;

    std::vector<int> hunted_in(const std::string& subfile, const size_t start) {
        std::vector<int> out;
        for (const size_t aim : aims_at) {
            const int what = bytes::u8(subfile, start + aim);
            if (what == hunt || what == capture) {
                out.push_back(bytes::u16(subfile, start + aim + 4));
            }
        }
        return out;
    }
}

int game::first_map_of(const std::vector<quest>& quests, const int kind) {
    int out = 0;
    for (const quest& one : quests) {
        if (std::ranges::contains(one.hunted, kind) && (out == 0 || one.map < out)) {
            out = one.map;
        }
    }
    return out;
}

std::vector<game::quest> game::quests_in(const std::string& subfile) {
    std::vector<size_t> offsets;
    for (size_t at = 0;; at += 4) {
        if (!bytes::fits(subfile, at, 4)) {
            throw std::runtime_error("The table of a quest subfile runs past its end");
        }
        const std::uint32_t offset = bytes::u32(subfile, at);
        if (offset == 0) {
            break;
        }
        if (offset >= subfile.size() || (!offsets.empty() && offset <= offsets.back())) {
            throw std::runtime_error(std::format("The table of a quest subfile has the offset {} out of order or past its end", offset));
        }
        offsets.push_back(offset);
    }
    if (offsets.empty() || offsets.front() != offsets.size() * 4 + 4) {
        throw std::runtime_error("The first quest of a subfile does not start right after its table");
    }
    std::vector<quest> out;
    for (size_t index = 0; index < offsets.size(); index++) {
        const size_t start = offsets.at(index);
        const size_t end = index + 1 < offsets.size() ? offsets.at(index + 1) : subfile.size();
        const size_t zero = subfile.find('\0', start + name_at);
        if (start + name_at >= end || zero == std::string::npos || zero >= end || zero == start + name_at) {
            throw std::runtime_error(std::format("The quest record at {} has no name within it", start));
        }
        out.push_back({bytes::u16(subfile, start + id_at), subfile.substr(start + name_at, zero - start - name_at), bytes::u8(subfile, start + map_at), hunted_in(subfile, start)});
    }
    return out;
}
