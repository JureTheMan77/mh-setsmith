#include "animation_reader.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <stdexcept>

#include "../util/bytes.h"

namespace {
    constexpr std::uint32_t none = 0xFFFFFFFF; // ends the list of hundreds, in a hundred there is no such animation
    constexpr std::size_t key_size = 8;

    // the time of the last key of all tracks
    int length_at(const std::string& pack, const std::size_t animation) {
        int out = 0;
        std::size_t group = animation + 20;
        for (std::uint32_t groups = bytes::u32(pack, animation + 4); groups > 0; groups--) {
            std::size_t track = group + 12;
            for (std::uint32_t tracks = bytes::u32(pack, group + 4); tracks > 0; tracks--) {
                const std::size_t keys = bytes::u32(pack, track + 4);
                out = std::max(out, static_cast<int>(static_cast<std::int16_t>(bytes::u16(pack, track + keys * key_size + 6))));
                track += bytes::u32(pack, track + 8);
            }
            group += bytes::u32(pack, group + 8);
        }
        return out;
    }
}

game::animation_lengths game::read_animation_lengths(const std::string& pack, const int first) {
    animation_lengths out;
    for (std::size_t hundred = 0; bytes::u32(pack, 8 * hundred) != none; hundred++) {
        const std::uint32_t count = bytes::u32(pack, 8 * hundred);
        const std::size_t row = bytes::u32(pack, 8 * hundred + 4);
        if (count > 100) {
            throw std::runtime_error(std::format("An animation pack holds {} animations in a hundred", count));
        }
        for (std::size_t index = 0; index < count; index++) {
            const std::uint32_t animation = bytes::u32(pack, row + 4 * index);
            if (animation != none) {
                out.emplace(first + static_cast<int>(100 * hundred + index), length_at(pack, animation));
            }
        }
    }
    return out;
}
