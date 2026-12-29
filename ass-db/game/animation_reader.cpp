#include "animation_reader.h"

#include <algorithm>
#include <bit>
#include <format>
#include <stdexcept>

#include "../util/bytes.h"

namespace {
    constexpr std::uint32_t none = 0xFFFFFFFF; // ends the list of hundreds, in a hundred there is no such animation
    constexpr std::size_t animation_header = 20; // its fourth number tells whether it is looped, the fifth one where
    constexpr std::size_t header = 12; // of a bone and of a track
    constexpr std::size_t key_size = 8;
    constexpr std::uint32_t channels = 0x1FF;

    // of a bone or a track, the next one stands behind it
    std::size_t length_of(const std::string& pack, const std::size_t start) {
        const std::size_t out = bytes::u32(pack, start + 8);
        if (out < header) {
            throw std::runtime_error(std::format("The animation at {:#x} has a bone or a track of {} bytes", start, out));
        }
        return out;
    }

    int s16(const std::string& pack, const std::size_t offset) {
        return static_cast<std::int16_t>(bytes::u16(pack, offset));
    }
}

std::map<int, std::size_t> game::find_animations(const std::string& pack, const int first) {
    std::map<int, std::size_t> out;
    for (std::size_t hundred = 0; bytes::u32(pack, 8 * hundred) != none; hundred++) {
        const std::uint32_t count = bytes::u32(pack, 8 * hundred);
        const std::size_t row = bytes::u32(pack, 8 * hundred + 4);
        if (count > 100) {
            throw std::runtime_error(std::format("An animation pack holds {} animations in a hundred", count));
        }
        for (std::size_t index = 0; index < count; index++) {
            const std::uint32_t start = bytes::u32(pack, row + 4 * index);
            if (start != none) {
                out.emplace(first + static_cast<int>(100 * hundred + index), start);
            }
        }
    }
    return out;
}

game::animation game::read_animation(const std::string& pack, const std::size_t start) {
    animation out;
    std::size_t bone = start + animation_header;
    for (std::uint32_t bones = bytes::u32(pack, start + 4); bones > 0; bones--) {
        std::vector<animation_track>& tracks = out.emplace_back();
        std::size_t track = bone + header;
        for (std::uint32_t left = bytes::u32(pack, bone + 4); left > 0; left--) {
            std::vector<animation_key> keys;
            for (std::size_t key = bytes::u32(pack, track + 4), at = track + header; key > 0; key--, at += key_size) {
                keys.push_back({s16(pack, at), s16(pack, at + 2), s16(pack, at + 4), s16(pack, at + 6)});
            }
            tracks.push_back({bytes::u32(pack, track) & channels, std::move(keys)});
            track += length_of(pack, track);
        }
        bone += length_of(pack, bone);
    }
    return out;
}

game::animation_lengths game::read_animation_lengths(const std::string& pack, const int first) {
    animation_lengths out;
    for (const auto& [number, start] : find_animations(pack, first)) {
        int length = 0;
        for (const std::vector<animation_track>& tracks : read_animation(pack, start)) {
            for (const animation_track& track : tracks) {
                length = std::max(length, track.keys.empty() ? 0 : track.keys.back().unit);
            }
        }
        const bool looped = bytes::u32(pack, start + 12) != 0;
        out.emplace(number, animation_length{length, looped ? static_cast<int>(std::bit_cast<float>(bytes::u32(pack, start + 16))) : 0});
    }
    return out;
}
