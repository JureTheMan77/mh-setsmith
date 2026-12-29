//
// The animations of the hunter, from the packs in DATA.BIN.
//

#ifndef MHFU_ASS_DB_ANIMATION_READER_H
#define MHFU_ASS_DB_ANIMATION_READER_H

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace game {
    struct animation_key {
        int value;
        int unit; // two units pass in a frame
        int before; // the slopes on both sides of the key
        int after;
    };

    // what one number of a bone does
    struct animation_track {
        std::uint32_t channel; // one bit: 8, 0x10 and 0x20 for the angles, 0x40, 0x80 and 0x100 for the origin, the ones below for the scale
        std::vector<animation_key> keys;
    };

    // the tracks of every bone in the order of the skeleton
    using animation = std::vector<std::vector<animation_track>>;

    // where the animations of a pack start, by number; first is the number of the first one; runtime_error when the pack is broken
    [[nodiscard]] std::map<int, std::size_t> find_animations(const std::string& pack, int first);
    [[nodiscard]] animation read_animation(const std::string& pack, std::size_t start);

    struct animation_length {
        int units = 0;
        int again = 0; // where a looped one goes on after its end
    };

    // by number
    using animation_lengths = std::map<int, animation_length>;

    // the time of the last key of all tracks
    [[nodiscard]] animation_lengths read_animation_lengths(const std::string& pack, int first);
}

#endif //MHFU_ASS_DB_ANIMATION_READER_H
