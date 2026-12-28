#include "game_data.h"

#include <format>
#include <stdexcept>

#include "../util/bytes.h"

namespace {
    // a quest record holds its id and its name at these offsets
    constexpr size_t id_at = 0x18;
    constexpr size_t name_at = 0x34;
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
        out.push_back({bytes::u16(subfile, start + id_at), subfile.substr(start + name_at, zero - start - name_at)});
    }
    return out;
}
